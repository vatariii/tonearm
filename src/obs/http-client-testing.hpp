// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Test seam for the HTTPS client: the same request code on another TCP port, so a
// local stalled server (accepting connections and never answering) can exercise
// cancellation and deadlines. TLS stays on and the URL policy applies unchanged;
// the plugin itself only ever calls httpGet(), which always uses port 443.

#ifdef _WIN32

#include "http-client.hpp"

namespace tonearm {

HttpResult httpGetOnPort(const HttpGet &request, const std::atomic<bool> &cancelled, unsigned short port);

} // namespace tonearm

#endif
