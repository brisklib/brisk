/*
 * Brisk
 *
 * Cross-platform application framework
 * --------------------------------------------------------------
 *
 * Copyright (C) 2025 Brisk Developers
 *
 * This file is part of the Brisk library.
 *
 * Brisk is dual-licensed under the GNU General Public License, version 2 (GPL-2.0+),
 * and a commercial license. You may use, modify, and distribute this software under
 * the terms of the GPL-2.0+ license if you comply with its conditions.
 *
 * You should have received a copy of the GNU General Public License along with this program.
 * If not, see <http://www.gnu.org/licenses/>.
 *
 * If you do not wish to be bound by the GPL-2.0+ license, you must purchase a commercial
 * license. For commercial licensing options, please visit: https://brisklib.com
 */
#include <algorithm>
#include <cctype>
#include <limits>

#include <emscripten.h>

#include <brisk/core/Text.hpp>
#include <brisk/network/Fetch.hpp>

namespace Brisk {

namespace {
struct BrowserFetchState {
    const HttpRequest& request;
    Rc<Stream> responseBody;
    HttpResponse response{ FetchErrorCode::ok };
};

// Asyncify can suspend only one operation per runtime. This also protects callbacks from re-entry.
thread_local bool browserFetchActive = false;
} // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void briskBrowserFetchHeaders(BrowserFetchState* state, int status,
                                                              const char* url, const char* headers) {
    state->response.httpCode     = status;
    state->response.effectiveUrl = url;
    state->response.headers      = toStrings(split(headers, "\r\n"));
    auto& lines                  = state->response.headers;
    lines.erase(std::remove_if(lines.begin(), lines.end(),
                               [](std::string_view line) {
                                   return line.empty();
                               }),
                lines.end());
}

extern "C" EMSCRIPTEN_KEEPALIVE int briskBrowserFetchData(BrowserFetchState* state, const std::byte* data,
                                                          size_t size, double current, double total) {
    if (size && (!state->responseBody || state->responseBody->write(data, size).bytes() != size))
        return 0;
    if (state->request.progressCallback) {
        const auto toCount = [](double value) {
            if (!(value > 0))
                return int64_t(0);
            if (value >= double(std::numeric_limits<int64_t>::max()))
                return std::numeric_limits<int64_t>::max();
            return static_cast<int64_t>(value);
        };
        state->request.progressCallback(toCount(current), toCount(total));
    }
    return 1;
}

// Asyncify suspends this synchronous API until browser Fetch completes. Calls may yield to the event
// loop; overlapping calls return recursiveApiCall. Do not call other Asyncify-suspending operations
// from callbacks. HTTP(S) only;
// followLocation=false and forbidden request headers return notBuiltIn. Uploads are buffered in memory.
// Browser policy controls CORS, TLS, referrers and accessible headers; cookies are omitted. Responses
// expose final headers only, and download progress totals can be absent or differ after decompression.
// Fetch reports network, CORS and TLS failures alike, so they all map to couldntConnect.
// clang-format off
EM_ASYNC_JS(
    int, browserFetch,
    (BrowserFetchState * state, const char* urlPtr, const char* methodPtr, const char* headersPtr,
     const char* refererPtr, const void* bodyPtr, size_t bodySize, int hasBody, double timeout),
    {
        const url         = UTF8ToString(urlPtr);
        const method      = UTF8ToString(methodPtr);
        const headerLines = UTF8ToString(headersPtr);
        const referer     = UTF8ToString(refererPtr);
        let target;
        try {
            target = new URL(url, globalThis.location && globalThis.location.href);
        } catch (_) {
            return 7;
        }
        if (target.protocol !== 'http:' && target.protocol !== 'https:')
            return 8;

        const headers = new Headers();
        try {
            for (const line of headerLines.split('\n')) {
                if (!line)
                    continue;
                const colon = line.indexOf(':');
                if (colon <= 0)
                    return 3;
                const name  = line.slice(0, colon).trim();
                const value = line.slice(colon + 1).trim();
                const lower = name.toLowerCase();
                // These headers are silently ignored or controlled by the browser's Fetch implementation.
                if ([
                        'accept-charset',
                        'accept-encoding',
                        'access-control-request-headers',
                        'access-control-request-method',
                        'connection',
                        'content-length',
                        'cookie',
                        'cookie2',
                        'date',
                        'dnt',
                        'expect',
                        'host',
                        'keep-alive',
                        'origin',
                        'permissions-policy',
                        'referer',
                        'set-cookie',
                        'te',
                        'trailer',
                        'transfer-encoding',
                        'upgrade',
                        'via',
                        'user-agent'
                    ]
                        .includes(lower) ||
                    lower.startsWith('proxy-') || lower.startsWith('sec-') ||
                    ([ 'x-http-method', 'x-http-method-override', 'x-method-override' ].includes(lower) &&
                     value.split(',').some(
                         v => [ 'CONNECT', 'TRACE', 'TRACK' ].includes(v.trim().toUpperCase()))))
                    return 4;
                headers.append(name, value);
            }
        } catch (_) {
            return 3;
        }

        const controller = new AbortController();
        let timer        = 0;
        let timedOut     = false;
        if (timeout > 0) {
            const deadline = performance.now() + timeout;
            const arm = () => {
                const remaining = deadline - performance.now();
                if (remaining <= 0) {
                    timedOut = true;
                    controller.abort();
                } else {
                    timer = setTimeout(arm, Math.min(remaining, 2147483647));
                }
            };
            arm();
        }
        try {
            const options = { method, headers, signal : controller.signal, credentials : 'omit' };
            if (referer)
                options.referrer = referer;
            if (hasBody)
                options.body = HEAPU8.slice(bodyPtr, bodyPtr + bodySize);
            const response = await fetch(target.href, options);
            if (response.type === 'opaque' || response.type === 'opaqueredirect')
                return 4;
            let headerText = "";
            response.headers.forEach((value, name) => { headerText += name + ': ' + value + '\r\n'; });
            const encoder         = new TextEncoder();
            const urlBytes        = encoder.encode(response.url + "\0");
            const headerBytes     = encoder.encode(headerText + "\0");
            const responseUrl     = _malloc(urlBytes.length);
            const responseHeaders = _malloc(headerBytes.length);
            if (!responseUrl || !responseHeaders) {
                if (responseUrl)
                    _free(responseUrl);
                if (responseHeaders)
                    _free(responseHeaders);
                return 5;
            }
            try {
                HEAPU8.set(urlBytes, responseUrl);
                HEAPU8.set(headerBytes, responseHeaders);
                _briskBrowserFetchHeaders(state, response.status, responseUrl, responseHeaders);
            } finally {
                _free(responseUrl);
                _free(responseHeaders);
            }
            const length = Number(response.headers.get('content-length'));
            const total  = Number.isFinite(length) && length > 0 ? length : 0;
            let current  = 0;
            if (response.body) {
                const reader = response.body.getReader();
                try {
                    for (;;) {
                        const result = await reader.read();
                        if (result.done)
                            break;
                        const chunk = result.value;
                        current += chunk.byteLength;
                        const data = _malloc(chunk.byteLength || 1);
                        if (!data)
                            return 5;
                        try {
                            HEAPU8.set(chunk, data);
                            if (!_briskBrowserFetchData(state, data, chunk.byteLength, current, total)) {
                                controller.abort();
                                return 6;
                            }
                        } finally {
                            _free(data);
                        }
                    }
                } finally {
                    reader.releaseLock();
                }
            }
            if (!current && !_briskBrowserFetchData(state, 0, 0, 0, total))
                return 6;
            return 0;
        } catch (_) {
            return timedOut ? 2 : 1;
        } finally {
            if (timer)
                clearTimeout(timer);
        }
    });
// clang-format on

[[nodiscard]] HttpResponse httpFetch(const HttpRequest& request, Rc<Stream> requestBody,
                                     Rc<Stream> responseBody) {
    if (browserFetchActive)
        return HttpResponse{ FetchErrorCode::recursiveApiCall };
    browserFetchActive = true;

    struct ResetActive {
        ~ResetActive() {
            browserFetchActive = false;
        }
    } resetActive;

    if (!request.followLocation)
        return HttpResponse{ FetchErrorCode::notBuiltIn };
    if (request.timeout.count() < 0)
        return HttpResponse{ FetchErrorCode::badFunctionArgument };

    const char* method;
    switch (request.method) {
    case HttpMethod::Auto:
        method = requestBody ? "POST" : "GET";
        break;
    case HttpMethod::Get:
        method = "GET";
        break;
    case HttpMethod::Post:
        method = "POST";
        break;
    case HttpMethod::Put:
        method = "PUT";
        break;
    case HttpMethod::Head:
        method = "HEAD";
        break;
    case HttpMethod::Delete:
        method = "DELETE";
        break;
    case HttpMethod::Patch:
        method = "PATCH";
        break;
    default:
        return HttpResponse{ FetchErrorCode::badFunctionArgument };
    }

    std::string headers;
    bool hasAuthorization = false;
    bool hasContentType   = false;
    for (const std::string& header : request.headers) {
        if (header.find_first_of("\r\n") != std::string::npos || header.find('\0') != std::string::npos)
            return HttpResponse{ FetchErrorCode::badFunctionArgument };
        const auto colon = header.find(':');
        if (colon == std::string::npos || colon == 0)
            return HttpResponse{ FetchErrorCode::badFunctionArgument };
        std::string name = header.substr(0, colon);
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        hasAuthorization |= name == "authorization";
        hasContentType |= name == "content-type";
        headers += header + '\n';
    }
    if (!hasAuthorization) {
        if (const auto* basic = std::get_if<HttpBasicAuth>(&request.authentication)) {
            const std::string credentials = basic->username + ":" + basic->password;
            headers += "Authorization: Basic " + toBase64(toBytesView(credentials)) + '\n';
        } else if (const auto* bearer = std::get_if<HttpBearerAuth>(&request.authentication)) {
            if (bearer->token.find_first_of("\r\n") != std::string::npos ||
                bearer->token.find('\0') != std::string::npos)
                return HttpResponse{ FetchErrorCode::badFunctionArgument };
            headers += "Authorization: Bearer " + bearer->token + '\n';
        }
    }
    if (request.url.find('\0') != std::string::npos || request.referer.find('\0') != std::string::npos)
        return HttpResponse{ FetchErrorCode::badFunctionArgument };

    const bool hasBody =
        requestBody && request.method != HttpMethod::Get && request.method != HttpMethod::Head;
    if (!hasContentType &&
        (request.method == HttpMethod::Post ||
         (hasBody && (request.method == HttpMethod::Auto || request.method == HttpMethod::Delete ||
                      request.method == HttpMethod::Patch))))
        headers += "Content-Type: application/x-www-form-urlencoded\n";
    Bytes body;
    if (hasBody) {
        auto data = requestBody->readUntilEnd();
        if (!data)
            return HttpResponse{ FetchErrorCode::readError };
        body = std::move(*data);
    }
    BrowserFetchState state{ request, std::move(responseBody) };
    const int result =
        browserFetch(&state, request.url.c_str(), method, headers.c_str(), request.referer.c_str(),
                     body.data(), body.size(), hasBody, double(request.timeout.count()));
    switch (result) {
    case 0:
        break;
    case 1:
        state.response.error = FetchErrorCode::couldntConnect;
        break;
    case 2:
        state.response.error = FetchErrorCode::operationTimedout;
        break;
    case 3:
        state.response.error = FetchErrorCode::badFunctionArgument;
        break;
    case 4:
        state.response.error = FetchErrorCode::notBuiltIn;
        break;
    case 5:
        state.response.error = FetchErrorCode::outOfMemory;
        break;
    case 6:
        state.response.error = FetchErrorCode::writeError;
        break;
    case 7:
        state.response.error = FetchErrorCode::urlMalformat;
        break;
    case 8:
        state.response.error = FetchErrorCode::unsupportedProtocol;
        break;
    default:
        state.response.error = FetchErrorCode::failedInit;
        break;
    }
    return std::move(state.response);
}

namespace Internal {
std::string fetchErrorCodeString(FetchErrorCode code) {
    switch (code) {
    case FetchErrorCode::ok:
        return "No error";
    case FetchErrorCode::notBuiltIn:
        return "Operation not supported by browser Fetch";
    case FetchErrorCode::badFunctionArgument:
        return "Invalid request argument";
    case FetchErrorCode::urlMalformat:
        return "Malformed URL";
    case FetchErrorCode::unsupportedProtocol:
        return "Unsupported protocol";
    case FetchErrorCode::couldntConnect:
        return "Browser network request failed (possibly CORS or TLS)";
    case FetchErrorCode::operationTimedout:
        return "Operation timed out";
    case FetchErrorCode::readError:
        return "Error reading request body";
    case FetchErrorCode::writeError:
        return "Error writing response body";
    case FetchErrorCode::outOfMemory:
        return "Out of memory";
    case FetchErrorCode::recursiveApiCall:
        return "Another browser fetch is active on this thread";
    default:
        return "Browser fetch error " + std::to_string(static_cast<int>(code));
    }
}
} // namespace Internal

std::pair<HttpResponse, Bytes> httpFetchBytes(const HttpRequest& request) {
    Rc<MemoryStream> memory = rcnew MemoryStream{};
    HttpResponse response   = httpFetch(request, nullptr, memory);
    return { std::move(response), std::move(memory->data()) };
}
} // namespace Brisk
