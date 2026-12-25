#include "nexcomp/net/http_client.hpp"
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#endif
namespace nexcomp {
#ifdef _WIN32
namespace {
std::wstring widen(const std::string& value) {
 if(value.empty()) return {};
 int count=MultiByteToWideChar(CP_UTF8,0,value.c_str(),-1,nullptr,0);
 if(count<=0) throw std::runtime_error("Invalid UTF-8 URL");
 std::wstring result(static_cast<std::size_t>(count),L'\0');
 MultiByteToWideChar(CP_UTF8,0,value.c_str(),-1,result.data(),count);
 result.pop_back(); return result;
}
struct Handle { HINTERNET value{}; ~Handle(){ if(value) WinHttpCloseHandle(value); } };
}
#endif
HttpResponse HttpClient::get(const std::string& url) const {
#ifdef _WIN32
 auto wide=widen(url);
 URL_COMPONENTS parts{}; parts.dwStructSize=sizeof(parts);
 parts.dwSchemeLength=parts.dwHostNameLength=parts.dwUrlPathLength=parts.dwExtraInfoLength=static_cast<DWORD>(-1);
 if(!WinHttpCrackUrl(wide.c_str(),0,0,&parts)) throw std::runtime_error("Invalid URL");
 if(parts.nScheme!=INTERNET_SCHEME_HTTP && parts.nScheme!=INTERNET_SCHEME_HTTPS) throw std::runtime_error("Only HTTP and HTTPS URLs are allowed");
 std::wstring host(parts.lpszHostName,parts.dwHostNameLength), path(parts.lpszUrlPath,parts.dwUrlPathLength);
 if(parts.dwExtraInfoLength) path.append(parts.lpszExtraInfo,parts.dwExtraInfoLength);
 Handle session{WinHttpOpen(L"NEXCOMP/0.1",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
 if(!session.value) throw std::runtime_error("WinHttpOpen failed");
 WinHttpSetTimeouts(session.value,10000,10000,15000,15000);
 Handle connection{WinHttpConnect(session.value,host.c_str(),parts.nPort,0)};
 if(!connection.value) throw std::runtime_error("WinHttpConnect failed");
 DWORD flags=parts.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0;
 Handle request{WinHttpOpenRequest(connection.value,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,flags)};
 if(!request.value) throw std::runtime_error("WinHttpOpenRequest failed");
 const wchar_t* headers=L"Accept: text/html,application/xhtml+xml,*/*;q=0.8\r\n";
 if(!WinHttpSendRequest(request.value,headers,static_cast<DWORD>(-1),WINHTTP_NO_REQUEST_DATA,0,0,0)||!WinHttpReceiveResponse(request.value,nullptr)) throw std::runtime_error("HTTP request failed");
 DWORD status=0,size=sizeof(status);
 if(!WinHttpQueryHeaders(request.value,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX)) throw std::runtime_error("Cannot read HTTP status");
 std::string body;
 for(;;){ DWORD available=0; if(!WinHttpQueryDataAvailable(request.value,&available)||available==0) break;
  if(body.size()+available>2'000'000) throw std::runtime_error("Response exceeds 2 MB limit");
  auto offset=body.size(); body.resize(offset+available); DWORD read=0;
  if(!WinHttpReadData(request.value,body.data()+offset,available,&read)) throw std::runtime_error("HTTP read failed");
  body.resize(offset+read);
 }
 return {static_cast<int>(status),"text/html",std::move(body)};
#else
 (void)url; throw std::runtime_error("WinHTTP backend is currently Windows-only");
#endif
}
}
