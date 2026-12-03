// SPDX-License-Identifier: GPL-2.0-or-later
#include "http-client.hpp"

#ifdef _WIN32

#include "http-client-testing.hpp"
#include "media/net_policy.hpp"

#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <vector>

#ifndef TONEARM_VERSION
#define TONEARM_VERSION "0.0.0"
#endif

namespace tonearm {

namespace {

// WinHTTP runs in asynchronous mode so that a request can be cancelled while it is
// blocked in DNS, connect, TLS, send or receive: closing the request handle aborts
// pending asynchronous work (closing a handle that another thread is using in
// synchronous mode is not allowed). The calling thread still waits for each step,
// but in short slices, so it notices cancellation and the overall deadline within
// a few tens of milliseconds.
constexpr auto kSlice = std::chrono::milliseconds(20);
constexpr DWORD kReadChunk = 64 * 1024;
// How long the caller waits, after closing a request, for WinHTTP's last callback.
// The state it shares with WinHTTP is reference counted, so this wait is not needed
// for memory safety; it keeps callbacks from outliving the request in normal use.
constexpr auto kCloseWait = std::chrono::milliseconds(2000);

using Clock = std::chrono::steady_clock;

struct Handle {
	HINTERNET h = nullptr;
	Handle() = default;
	explicit Handle(HINTERNET value) : h(value) {}
	~Handle() { reset(); }
	Handle(const Handle &) = delete;
	Handle &operator=(const Handle &) = delete;
	void reset(HINTERNET value = nullptr)
	{
		if (h)
			WinHttpCloseHandle(h);
		h = value;
	}
	explicit operator bool() const { return h != nullptr; }
	operator HINTERNET() const { return h; }
};

// State one request handle shares with WinHTTP's callback threads. One reference
// belongs to the request code, one to WinHTTP (given up on HANDLE_CLOSING, the
// last callback for a handle), so it outlives both. The read buffer lives here
// too: a cancelled read may still complete into it.
struct AsyncState {
	std::mutex m;
	std::condition_variable cv;
	bool done = false;   // the pending step completed (successfully or not)
	bool failed = false;
	DWORD error = 0;
	DWORD bytes = 0;     // DATA_AVAILABLE count or READ_COMPLETE length
	bool closed = false; // HANDLE_CLOSING received
	std::vector<char> buffer = std::vector<char>(kReadChunk);
	std::atomic<int> refs{1};

	void release()
	{
		if (refs.fetch_sub(1, std::memory_order_acq_rel) == 1)
			delete this;
	}
};

void CALLBACK onStatus(HINTERNET, DWORD_PTR context, DWORD status, LPVOID info, DWORD infoLength)
{
	auto *st = reinterpret_cast<AsyncState *>(context);
	if (!st)
		return;
	bool closing = false;
	{
		std::lock_guard<std::mutex> lock(st->m);
		switch (status) {
		case WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE:
		case WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE:
			st->done = true;
			break;
		case WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE:
			st->bytes = info && infoLength >= sizeof(DWORD) ? *static_cast<const DWORD *>(info) : 0;
			st->done = true;
			break;
		case WINHTTP_CALLBACK_STATUS_READ_COMPLETE:
			st->bytes = infoLength;
			st->done = true;
			break;
		case WINHTTP_CALLBACK_STATUS_REQUEST_ERROR: {
			const auto *r = static_cast<const WINHTTP_ASYNC_RESULT *>(info);
			st->error = r ? r->dwError : ERROR_WINHTTP_INTERNAL_ERROR;
			st->failed = true;
			st->done = true;
			break;
		}
		case WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING:
			st->closed = true;
			closing = true;
			break;
		default:
			return; // progress notifications: nothing to wake for
		}
		st->cv.notify_all();
	}
	if (closing)
		st->release(); // WinHTTP's reference; nothing touches `st` after this
}

// One request handle with its callback state. Closing it cancels pending work.
class AsyncRequest {
public:
	explicit AsyncRequest(HINTERNET request) : request_(request)
	{
		if (!request_)
			return;
		state_ = new AsyncState;
		DWORD_PTR context = reinterpret_cast<DWORD_PTR>(state_);
		if (!WinHttpSetOption(request_, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof(context)))
			return;
		state_->refs.fetch_add(1); // WinHTTP's, from the moment a callback can arrive
		if (WinHttpSetStatusCallback(request_, onStatus, WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS | WINHTTP_CALLBACK_FLAG_HANDLES, 0) ==
		    WINHTTP_INVALID_STATUS_CALLBACK) {
			state_->refs.fetch_sub(1); // no callback will ever come
			return;
		}
		callbackSet_ = true;
	}

	~AsyncRequest()
	{
		if (request_) {
			WinHttpCloseHandle(request_);
			if (callbackSet_) {
				std::unique_lock<std::mutex> lock(state_->m);
				state_->cv.wait_for(lock, kCloseWait, [&] { return state_->closed; });
			}
		}
		if (state_)
			state_->release();
	}

	AsyncRequest(const AsyncRequest &) = delete;
	AsyncRequest &operator=(const AsyncRequest &) = delete;

	bool usable() const { return request_ && callbackSet_; }
	HINTERNET handle() const { return request_; }
	DWORD_PTR context() const { return reinterpret_cast<DWORD_PTR>(state_); }
	AsyncState &state() { return *state_; }

	void arm()
	{
		std::lock_guard<std::mutex> lock(state_->m);
		state_->done = false;
		state_->failed = false;
		state_->bytes = 0;
	}

	// Waits for the step started after arm(). False on failure, cancellation or the
	// deadline; the destructor then closes the handle, which aborts the step.
	bool wait(const std::atomic<bool> &cancelled, Clock::time_point deadline)
	{
		std::unique_lock<std::mutex> lock(state_->m);
		while (!state_->done) {
			if (cancelled.load() || Clock::now() >= deadline)
				return false;
			state_->cv.wait_for(lock, kSlice);
		}
		return !state_->failed;
	}

private:
	HINTERNET request_ = nullptr;
	AsyncState *state_ = nullptr;
	bool callbackSet_ = false;
};

std::wstring ascii(const std::string &s)
{
	return std::wstring(s.begin(), s.end()); // parseHttpsUrl only accepts ASCII
}

std::string narrowAscii(const std::wstring &w)
{
	std::string out;
	out.reserve(w.size());
	for (wchar_t c : w) {
		if (c <= 0 || c >= 0x80)
			return {}; // a Location with raw non-ASCII is refused rather than guessed
		out += static_cast<char>(c);
	}
	return out;
}

std::optional<std::wstring> stringHeader(HINTERNET request, DWORD which)
{
	DWORD bytes = 0;
	WinHttpQueryHeaders(request, which, WINHTTP_HEADER_NAME_BY_INDEX, WINHTTP_NO_OUTPUT_BUFFER, &bytes, WINHTTP_NO_HEADER_INDEX);
	if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || bytes == 0 || bytes > 16 * 1024)
		return std::nullopt;
	std::wstring value(bytes / sizeof(wchar_t) + 1, L'\0');
	if (!WinHttpQueryHeaders(request, which, WINHTTP_HEADER_NAME_BY_INDEX, value.data(), &bytes, WINHTTP_NO_HEADER_INDEX))
		return std::nullopt;
	value.resize(bytes / sizeof(wchar_t));
	return value;
}

} // namespace

const wchar_t *tonearmUserAgent()
{
	static const std::wstring ua = L"Tonearm/" + ascii(TONEARM_VERSION) + L" (OBS Studio)";
	return ua.c_str();
}

HttpResult httpGetOnPort(const HttpGet &req, const std::atomic<bool> &cancelled, unsigned short port)
{
	HttpResult result;
	if (cancelled)
		return result;
	const Clock::time_point deadline =
		req.totalMs > 0 ? Clock::now() + std::chrono::milliseconds(req.totalMs) : Clock::time_point::max();
	Handle session(WinHttpOpen(tonearmUserAgent(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
				   WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC));
	if (!session)
		return result;
	// Per-step limits; the overall deadline (when set) and cancellation are checked
	// between and during steps.
	WinHttpSetTimeouts(session, req.resolveMs, req.connectMs, req.sendMs, req.receiveMs);
	DWORD never = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
	WinHttpSetOption(session, WINHTTP_OPTION_REDIRECT_POLICY, &never, sizeof(never));

	std::string url = req.url;
	for (int hop = 0; hop <= kMaxRedirects; ++hop) {
		if (cancelled)
			return result;
		const auto parsed = parseHttpsUrl(url);
		if (!parsed || !req.allowUrl || !req.allowUrl(url)) {
			result.rejected = true;
			return result;
		}
		result.finalUrl = url;
		Handle connection(WinHttpConnect(session, ascii(parsed->host).c_str(), port, 0));
		if (!connection || cancelled)
			return result;
		AsyncRequest request(WinHttpOpenRequest(connection, L"GET", ascii(parsed->target).c_str(), nullptr, WINHTTP_NO_REFERER,
							 WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
		if (!request.usable() || cancelled)
			return result;
		const HINTERNET h = request.handle();
		// Also on the request handle, so no redirect is ever followed behind the policy's back.
		if (!WinHttpSetOption(h, WINHTTP_OPTION_REDIRECT_POLICY, &never, sizeof(never)))
			return result;
		const wchar_t *headers = req.headers ? req.headers : WINHTTP_NO_ADDITIONAL_HEADERS;
		const DWORD headerLength = req.headers ? static_cast<DWORD>(-1) : 0;
		request.arm();
		if (!WinHttpSendRequest(h, headers, headerLength, WINHTTP_NO_REQUEST_DATA, 0, 0, request.context()) ||
		    !request.wait(cancelled, deadline))
			return result;
		request.arm();
		if (!WinHttpReceiveResponse(h, nullptr) || !request.wait(cancelled, deadline))
			return result;
		DWORD status = 0, size = sizeof(status);
		if (!WinHttpQueryHeaders(h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status,
					 &size, WINHTTP_NO_HEADER_INDEX))
			return result;

		if (isRedirectStatus(status)) {
			const auto location = stringHeader(h, WINHTTP_QUERY_LOCATION);
			const std::string loc = location ? narrowAscii(*location) : std::string();
			const auto next = loc.empty() ? std::nullopt : resolveRedirect(url, loc);
			if (!next) {
				result.rejected = true;
				return result;
			}
			url = *next; // checked against allowUrl at the top of the loop
			continue;
		}

		result.status = status;
		if (status != 200) {
			if (status == 429 || status == 503)
				if (const auto ra = stringHeader(h, WINHTTP_QUERY_RETRY_AFTER))
					result.retryAfter = parseRetryAfterSeconds(narrowAscii(*ra));
			return result;
		}

		std::size_t total = 0;
		AsyncState &st = request.state();
		for (;;) {
			if (cancelled)
				return result;
			request.arm();
			if (!WinHttpQueryDataAvailable(h, nullptr) || !request.wait(cancelled, deadline))
				return result;
			const DWORD available = st.bytes; // stable: no step is pending now
			if (available == 0)
				break;
			// Read at most one bounded chunk at a time; the total cap is checked on what
			// actually arrived, without overflow.
			const DWORD want = std::min<DWORD>(available, kReadChunk);
			request.arm();
			if (!WinHttpReadData(h, st.buffer.data(), want, nullptr) || !request.wait(cancelled, deadline))
				return result;
			const DWORD read = std::min<DWORD>(st.bytes, want);
			if (read == 0)
				break;
			if (read > req.cap || total > req.cap - read)
				return result; // over the size limit: fail rather than truncate
			total += read;
			if (req.sink) {
				if (!req.sink(st.buffer.data(), read))
					return result;
			} else {
				result.body.append(st.buffer.data(), read);
			}
		}
		result.ok = true;
		return result;
	}
	result.rejected = true; // too many redirects
	return result;
}

HttpResult httpGet(const HttpGet &req, const std::atomic<bool> &cancelled)
{
	return httpGetOnPort(req, cancelled, INTERNET_DEFAULT_HTTPS_PORT);
}

} // namespace tonearm

#endif
