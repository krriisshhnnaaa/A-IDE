#include "ced/GeminiClient.hpp"

#include <curl/curl.h>

#include <mutex>

namespace ced {

namespace {

std::once_flag g_curlInitOnce;

std::size_t writeBodyCallback(char* ptr, std::size_t size, std::size_t nmemb, void* userdata) {
    const std::size_t total = size * nmemb;
    auto* out = static_cast<std::string*>(userdata);
    out->append(ptr, total);
    return total;
}

} // namespace

CurlGeminiTransport::CurlGeminiTransport() {
    std::call_once(g_curlInitOnce, []() {
        ::curl_global_init(CURL_GLOBAL_DEFAULT);
    });
}

CurlGeminiTransport::~CurlGeminiTransport() = default;

HttpResponse CurlGeminiTransport::postJson(const std::string& url,
                                           const std::string& apiKey,
                                           const std::string& jsonBody) {
    HttpResponse resp;
    CURL* curl = ::curl_easy_init();
    if (!curl) {
        resp.transportError = "Failed to initialize libcurl handle";
        return resp;
    }

    struct curl_slist* headers = nullptr;
    const std::string keyHeader = "x-goog-api-key: " + apiKey;
    headers = ::curl_slist_append(headers, keyHeader.c_str());
    headers = ::curl_slist_append(headers, "Content-Type: application/json");

    char errBuf[CURL_ERROR_SIZE]{};
    ::curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    ::curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    ::curl_easy_setopt(curl, CURLOPT_POST, 1L);
    ::curl_easy_setopt(curl, CURLOPT_POSTFIELDS, jsonBody.c_str());
    ::curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(jsonBody.size()));
    ::curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeBodyCallback);
    ::curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);
    ::curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errBuf);
    ::curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
    ::curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);

    const CURLcode rc = ::curl_easy_perform(curl);
    if (rc != CURLE_OK) {
        resp.transportError = (*errBuf != '\0') ? errBuf : ::curl_easy_strerror(rc);
    } else {
        ::curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.statusCode);
    }

    ::curl_slist_free_all(headers);
    ::curl_easy_cleanup(curl);
    return resp;
}

} // namespace ced
