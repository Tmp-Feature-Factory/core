#pragma once

#include "helix/app_controller.hpp"

#include <atomic>
#include <string>
#include <thread>

namespace helix {

/**
 * Tiny HTTP control plane for e2e / automation.
 * Endpoints:
 *   GET  /health
 *   GET  /api/state
 *   GET  /api/screens
 *   POST /api/navigate   {"screen":"settings"}
 *   POST /api/action     {"action":"start"}
 *   POST /api/tick       {"seconds":1}
 */
class HttpApiServer {
public:
  HttpApiServer(AppController& app, int port);
  ~HttpApiServer();

  HttpApiServer(const HttpApiServer&) = delete;
  HttpApiServer& operator=(const HttpApiServer&) = delete;

  bool start();
  void stop();
  bool running() const { return running_; }
  int port() const { return port_; }

private:
  void serveLoop(int serverFd);
  std::string handleRequest(const std::string& method, const std::string& path, const std::string& body);

  AppController& app_;
  int port_;
  std::atomic<bool> running_{false};
  std::atomic<bool> stopRequested_{false};
  std::thread thread_;
  int serverFd_ = -1;
};

} // namespace helix
