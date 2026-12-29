#include "helix/http_api.hpp"

#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#if defined(_WIN32)
#  define WIN32_LEAN_AND_MEAN
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  pragma comment(lib, "Ws2_32.lib")
using socket_t = SOCKET;
static constexpr socket_t kInvalidSocket = INVALID_SOCKET;
static void closeSocket(socket_t s) { closesocket(s); }
#else
#  include <arpa/inet.h>
#  include <netinet/in.h>
#  include <sys/socket.h>
#  include <unistd.h>
using socket_t = int;
static constexpr socket_t kInvalidSocket = -1;
static void closeSocket(socket_t s) { ::close(s); }
#endif

namespace helix {

namespace {

std::string jsonGetString(const std::string& body, const std::string& key) {
  const std::string needle = "\"" + key + "\"";
  const auto pos = body.find(needle);
  if (pos == std::string::npos) return {};
  const auto colon = body.find(':', pos + needle.size());
  if (colon == std::string::npos) return {};
  const auto firstQuote = body.find('"', colon + 1);
  if (firstQuote == std::string::npos) return {};
  const auto secondQuote = body.find('"', firstQuote + 1);
  if (secondQuote == std::string::npos) return {};
  return body.substr(firstQuote + 1, secondQuote - firstQuote - 1);
}

int jsonGetInt(const std::string& body, const std::string& key, int fallback) {
  const std::string needle = "\"" + key + "\"";
  const auto pos = body.find(needle);
  if (pos == std::string::npos) return fallback;
  const auto colon = body.find(':', pos + needle.size());
  if (colon == std::string::npos) return fallback;
  std::size_t i = colon + 1;
  while (i < body.size() && (body[i] == ' ' || body[i] == '\t')) ++i;
  try {
    return std::stoi(body.substr(i));
  } catch (...) {
    return fallback;
  }
}

std::string httpResponse(int status, const std::string& body, const std::string& contentType = "application/json") {
  const char* reason = status == 200 ? "OK" : status == 400 ? "Bad Request" : status == 404 ? "Not Found" : "Error";
  std::ostringstream out;
  out << "HTTP/1.1 " << status << " " << reason << "\r\n"
      << "Content-Type: " << contentType << "\r\n"
      << "Content-Length: " << body.size() << "\r\n"
      << "Access-Control-Allow-Origin: *\r\n"
      << "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
      << "Access-Control-Allow-Headers: Content-Type\r\n"
      << "Connection: close\r\n\r\n"
      << body;
  return out.str();
}

} // namespace

HttpApiServer::HttpApiServer(AppController& app, int port) : app_(app), port_(port) {}

HttpApiServer::~HttpApiServer() {
  stop();
}

bool HttpApiServer::start() {
  if (running_) return true;

#if defined(_WIN32)
  WSADATA wsaData;
  if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
    return false;
  }
#endif

  socket_t fd = ::socket(AF_INET, SOCK_STREAM, 0);
  if (fd == kInvalidSocket) {
    return false;
  }

  int yes = 1;
#if defined(_WIN32)
  setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));
#else
  setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
#endif

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(static_cast<uint16_t>(port_));

  if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
    closeSocket(fd);
    return false;
  }
  if (::listen(fd, 16) != 0) {
    closeSocket(fd);
    return false;
  }

  serverFd_ = static_cast<int>(fd);
  stopRequested_ = false;
  running_ = true;
  thread_ = std::thread([this, fd]() { serveLoop(static_cast<int>(fd)); });
  return true;
}

void HttpApiServer::stop() {
  stopRequested_ = true;
  if (serverFd_ != -1) {
    closeSocket(static_cast<socket_t>(serverFd_));
    serverFd_ = -1;
  }
  if (thread_.joinable()) {
    thread_.join();
  }
  running_ = false;
#if defined(_WIN32)
  WSACleanup();
#endif
}

void HttpApiServer::serveLoop(int serverFd) {
  while (!stopRequested_) {
    sockaddr_in client{};
    socklen_t len = sizeof(client);
    socket_t clientFd = ::accept(static_cast<socket_t>(serverFd), reinterpret_cast<sockaddr*>(&client), &len);
    if (clientFd == kInvalidSocket) {
      break;
    }

    std::string request;
    char buf[4096];
    while (true) {
#if defined(_WIN32)
      const int n = recv(clientFd, buf, sizeof(buf), 0);
#else
      const ssize_t n = ::recv(clientFd, buf, sizeof(buf), 0);
#endif
      if (n <= 0) break;
      request.append(buf, static_cast<std::size_t>(n));
      if (request.find("\r\n\r\n") != std::string::npos) break;
      if (request.size() > 1024 * 1024) break;
    }

    std::string method = "GET";
    std::string path = "/";
    std::string body;
    {
      std::istringstream iss(request);
      iss >> method >> path;
      const auto headerEnd = request.find("\r\n\r\n");
      if (headerEnd != std::string::npos) {
        body = request.substr(headerEnd + 4);
      }
    }

    const std::string response = handleRequest(method, path, body);
#if defined(_WIN32)
    send(clientFd, response.data(), static_cast<int>(response.size()), 0);
#else
    ::send(clientFd, response.data(), response.size(), 0);
#endif
    closeSocket(clientFd);
  }
  running_ = false;
}

std::string HttpApiServer::handleRequest(const std::string& method, const std::string& path, const std::string& body) {
  if (method == "OPTIONS") {
    return httpResponse(200, "{}");
  }

  if (method == "GET" && path == "/health") {
    return httpResponse(200, "{\"ok\":true,\"service\":\"helix\",\"version\":\"" HELIX_VERSION "\"}");
  }

  if (method == "GET" && path == "/api/state") {
    return httpResponse(200, app_.jsonState());
  }

  if (method == "GET" && path == "/api/screens") {
    std::ostringstream out;
    out << "{\"screens\":[";
    const auto catalog = app_.screens().catalog();
    for (std::size_t i = 0; i < catalog.size(); ++i) {
      if (i) out << ",";
      out << "{\"id\":\"" << catalog[i].name << "\",\"title\":\"" << catalog[i].title << "\",\"actions\":[";
      for (std::size_t a = 0; a < catalog[i].actions.size(); ++a) {
        if (a) out << ",";
        out << "\"" << catalog[i].actions[a] << "\"";
      }
      out << "]}";
    }
    out << "]}";
    return httpResponse(200, out.str());
  }

  if (method == "POST" && path == "/api/navigate") {
    const auto screen = jsonGetString(body, "screen");
    if (screen.empty()) {
      return httpResponse(400, "{\"ok\":false,\"error\":\"missing screen\"}");
    }
    const auto guard = app_.lock();
    app_.screens().navigateTo(screen);
    return httpResponse(200, app_.jsonState());
  }

  if (method == "POST" && path == "/api/action") {
    const auto action = jsonGetString(body, "action");
    if (action.empty()) {
      return httpResponse(400, "{\"ok\":false,\"error\":\"missing action\"}");
    }
    const auto guard = app_.lock(); // reply with the state this action produced
    const bool ok = app_.performAction(action);
    if (!ok) {
      return httpResponse(400, "{\"ok\":false,\"error\":\"unknown or failed action\",\"action\":\"" + action + "\"}");
    }
    return httpResponse(200, app_.jsonState());
  }

  if (method == "POST" && path == "/api/tick") {
    const int seconds = jsonGetInt(body, "seconds", 1);
    const auto guard = app_.lock();
    app_.tick(seconds);
    return httpResponse(200, app_.jsonState());
  }

  return httpResponse(404, "{\"ok\":false,\"error\":\"not found\"}");
}

} // namespace helix
