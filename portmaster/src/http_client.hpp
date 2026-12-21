#pragma once

#include "weather_service.hpp"

namespace localtv {

class CurlHttpClient : public HttpClient {
public:
    CurlHttpClient();
    ~CurlHttpClient() override;

    std::optional<std::string> get(const std::string& url, int timeout_sec) override;
};

}  // namespace localtv
