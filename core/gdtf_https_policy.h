// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include <curl/curl.h>
#include <string_view>

namespace gdtf_share {
inline bool ConfigureHttps(CURL *curl, bool login) {
#if LIBCURL_VERSION_NUM >= 0x075500
    if (curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https") != CURLE_OK ||
        curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "https") != CURLE_OK)
        return false;
#else
    if (curl_easy_setopt(curl, CURLOPT_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS)) != CURLE_OK ||
        curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS)) != CURLE_OK)
        return false;
#endif
    // Login carries the password in the POST body, outside curl's auth protection.
    return curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, login ? 0L : 1L) == CURLE_OK &&
           curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 8L) == CURLE_OK &&
           curl_easy_setopt(curl, CURLOPT_UNRESTRICTED_AUTH, 0L) == CURLE_OK &&
           curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L) == CURLE_OK &&
           curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L) == CURLE_OK;
}

inline bool LoginRedirectAllowed(std::string_view url) {
    return url.starts_with("https://gdtf-share.com/") ||
           url.starts_with("https://gdtf-share.com:443/");
}
} // namespace gdtf_share
