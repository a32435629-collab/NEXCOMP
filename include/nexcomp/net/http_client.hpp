#pragma once
#include <string>
namespace nexcomp {
struct HttpResponse { int status{}; std::string content_type, body; };
class HttpClient { public: HttpResponse get(const std::string& url) const; };
}
