// SPDX-License-Identifier: GPL-2.0-or-later
// Windows test: the HTTPS client stops promptly when cancelled or past its overall
// deadline, even while blocked in the TLS handshake. Uses only a local loopback
// server that accepts connections and never answers (or closes them at once); no
// public endpoint is contacted and TLS validation is not relaxed.
#include "obs/http-client-testing.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

using namespace tonearm;
using Clock = std::chrono::steady_clock;

namespace {

int failures = 0;

void check(bool ok, const char *what)
{
	std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		++failures;
}

long long msSince(Clock::time_point t)
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t).count();
}

// Loopback server: accepts connections and either holds them silently (a tarpit)
// or closes them immediately.
class LocalServer {
public:
	explicit LocalServer(bool closeImmediately) : close_(closeImmediately)
	{
		sock_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		sockaddr_in a{};
		a.sin_family = AF_INET;
		a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		a.sin_port = 0;
		bind(sock_, reinterpret_cast<sockaddr *>(&a), sizeof(a));
		int len = sizeof(a);
		getsockname(sock_, reinterpret_cast<sockaddr *>(&a), &len);
		port_ = ntohs(a.sin_port);
		listen(sock_, 16);
		thread_ = std::thread([this] { run(); });
	}
	~LocalServer()
	{
		stop_ = true;
		closesocket(sock_); // unblocks accept()
		thread_.join();
		std::lock_guard<std::mutex> l(m_);
		for (SOCKET c : held_)
			closesocket(c);
	}
	unsigned short port() const { return port_; }
	int accepted() const { return accepted_.load(); }

private:
	void run()
	{
		while (!stop_) {
			SOCKET c = accept(sock_, nullptr, nullptr);
			if (c == INVALID_SOCKET)
				return;
			++accepted_;
			if (close_) {
				closesocket(c);
			} else {
				std::lock_guard<std::mutex> l(m_);
				held_.push_back(c);
			}
		}
	}
	SOCKET sock_ = INVALID_SOCKET;
	unsigned short port_ = 0;
	bool close_;
	std::atomic<bool> stop_{false};
	std::atomic<int> accepted_{0};
	std::mutex m_;
	std::vector<SOCKET> held_;
	std::thread thread_;
};

HttpGet localRequest()
{
	HttpGet req;
	req.url = "https://127.0.0.1/tonearm-test";
	req.allowUrl = [](const std::string &url) { return url.rfind("https://127.0.0.1/", 0) == 0; };
	// Generous per-step limits, so only cancellation or the overall deadline can end the call early.
	req.resolveMs = req.connectMs = req.sendMs = req.receiveMs = 30000;
	return req;
}

void cancelWhileStalled()
{
	LocalServer server(false);
	std::atomic<bool> cancelled{false};
	HttpResult result;
	Clock::time_point cancelAt{};
	std::atomic<bool> finished{false};
	std::thread worker([&] {
		result = httpGetOnPort(localRequest(), cancelled, server.port());
		finished = true;
	});
	// Wait until the client has connected and is waiting in the TLS handshake.
	const auto waitStart = Clock::now();
	while (server.accepted() < 1 && !finished.load() && msSince(waitStart) < 5000)
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	std::printf("     connected after %lld ms\n", msSince(waitStart));
	std::this_thread::sleep_for(std::chrono::milliseconds(200));
	const bool stalled = !finished.load();
	cancelAt = Clock::now();
	cancelled = true;
	worker.join();
	const long long latency = msSince(cancelAt);
	std::printf("     cancel latency %lld ms (accepted %d)\n", latency, server.accepted());
	check(stalled && server.accepted() >= 1, "request was blocked on the stalled server before cancel");
	check(latency < 250, "cancel returns within 250 ms");
	check(!result.ok && result.status == 0, "cancelled request reports no answer");
}

void overallDeadline()
{
	LocalServer server(false);
	std::atomic<bool> cancelled{false};
	HttpGet req = localRequest();
	req.totalMs = 600;
	const auto start = Clock::now();
	const HttpResult r = httpGetOnPort(req, cancelled, server.port());
	const long long took = msSince(start);
	std::printf("     deadline request took %lld ms\n", took);
	check(took >= 550 && took < 1200, "overall deadline ends a stalled request on time");
	check(!r.ok && r.status == 0, "deadline request reports no answer");
}

void closedAndRefused()
{
	std::atomic<bool> cancelled{false};
	{
		LocalServer server(true);
		const auto start = Clock::now();
		const HttpResult r = httpGetOnPort(localRequest(), cancelled, server.port());
		check(!r.ok && r.status == 0 && msSince(start) < 5000, "connection closed by server fails cleanly");
	}
	unsigned short freePort = 0;
	{
		LocalServer probe(true);
		freePort = probe.port();
	} // now nothing listens there
	const auto start = Clock::now();
	const HttpResult r = httpGetOnPort(localRequest(), cancelled, freePort);
	check(!r.ok && r.status == 0 && msSince(start) < 5000, "refused connection fails cleanly");
}

void policyStillApplies()
{
	std::atomic<bool> cancelled{false};
	HttpGet req = localRequest();
	req.url = "http://127.0.0.1/tonearm-test"; // not HTTPS
	check(httpGetOnPort(req, cancelled, 1).rejected, "non-HTTPS URL is rejected before connecting");
	req = localRequest();
	req.allowUrl = [](const std::string &) { return false; };
	check(httpGetOnPort(req, cancelled, 1).rejected, "allowUrl veto is honoured");
}

void manyCancellations()
{
	// Repeated cancel/teardown must not leak or crash (WinHTTP callbacks racing teardown).
	LocalServer server(false);
	bool allFast = true;
	for (int i = 0; i < 20; ++i) {
		std::atomic<bool> cancelled{false};
		std::thread worker([&] { httpGetOnPort(localRequest(), cancelled, server.port()); });
		std::this_thread::sleep_for(std::chrono::milliseconds(20 + (i % 5) * 15));
		const auto t = Clock::now();
		cancelled = true;
		worker.join();
		if (msSince(t) >= 250)
			allFast = false;
	}
	check(allFast, "20 cancellations at varied points all return within 250 ms");
}

} // namespace

int main()
{
	WSADATA wsa;
	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
		return 2;
	policyStillApplies();
	cancelWhileStalled();
	overallDeadline();
	closedAndRefused();
	manyCancellations();
	WSACleanup();
	std::printf("%s\n", failures ? "FAILED" : "OK");
	return failures ? 1 : 0;
}
