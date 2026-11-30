#pragma once

#include <string>

namespace ced {

struct HttpResponse {
    long statusCode = 0;
    std::string body;
    std::string transportError;
};

/**
 * Abstraction for HTTP POST JSON transport (implemented via libcurl in production
 * and mocked in unit tests).
 */
class IGeminiTransport {
public:
    virtual ~IGeminiTransport() = default;
    virtual HttpResponse postJson(const std::string& url,
                                  const std::string& apiKey,
                                  const std::string& jsonBody) = 0;
};

class CurlGeminiTransport final : public IGeminiTransport {
public:
    CurlGeminiTransport();
    ~CurlGeminiTransport() override;

    HttpResponse postJson(const std::string& url,
                          const std::string& apiKey,
                          const std::string& jsonBody) override;
};

} // namespace ced
