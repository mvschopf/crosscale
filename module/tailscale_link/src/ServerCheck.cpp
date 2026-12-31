#include "ServerCheck.h"

#include <Logging.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/sockets.h>

#include <cerrno>
#include <new>

#include "NameResolver.h"

namespace tailscale {

namespace {

constexpr uint32_t STACK_BYTES = 6144;
constexpr UBaseType_t PRIORITY = 1;  // Same as the main loop
constexpr timeval CONNECT_TIME_LIMIT = {.tv_sec = 8, .tv_usec = 0};
// The first packets can be lost, above all when the server has just heard of this
// reader. A new attempt asks at once; a waiting one would ask ever more rarely.
constexpr int CONNECT_ATTEMPTS = 3;

// Waits for the end of a connection attempt. Returns its error, 0 for none.
int connectionError(const int fd) {
  fd_set writable;
  FD_ZERO(&writable);
  FD_SET(fd, &writable);
  timeval limit = CONNECT_TIME_LIMIT;
  if (lwip_select(fd + 1, nullptr, &writable, nullptr, &limit) <= 0) return ETIMEDOUT;
  int error = 0;
  socklen_t size = sizeof(error);
  return lwip_getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) == 0 ? error : errno;
}

ServerCheckResult tryConnection(const uint32_t address, const uint16_t port) {
  const int fd = lwip_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (fd < 0) return ServerCheckResult::NoAnswer;
  lwip_fcntl(fd, F_SETFL, O_NONBLOCK);
  sockaddr_in to = {};
  to.sin_family = AF_INET;
  to.sin_port = htons(port);
  to.sin_addr.s_addr = htonl(address);
  int error = 0;
  if (lwip_connect(fd, reinterpret_cast<const sockaddr*>(&to), sizeof(to)) != 0) {
    error = errno == EINPROGRESS ? connectionError(fd) : errno;
  }
  lwip_close(fd);
  if (error == 0) return ServerCheckResult::Reached;
  LOG_INF("TS", "Test connection: error %d", error);
  // lwIP reports a refused connection as a reset one.
  return error == ECONNREFUSED || error == ECONNRESET ? ServerCheckResult::Refused : ServerCheckResult::NoAnswer;
}

}  // namespace

std::shared_ptr<const ServerCheck> ServerCheck::start(ServerAddress server) {
  std::shared_ptr<ServerCheck> check(new (std::nothrow) ServerCheck(std::move(server)));
  if (!check) return nullptr;
  auto* forTask = new (std::nothrow) std::shared_ptr<ServerCheck>(check);
  if (forTask == nullptr) return nullptr;
  if (xTaskCreate(&ServerCheck::taskEntry, "ts_check", STACK_BYTES, forTask, PRIORITY, nullptr) == pdPASS) return check;
  LOG_ERR("TS", "OOM: check task, %u bytes", static_cast<unsigned>(STACK_BYTES));
  delete forTask;
  return nullptr;
}

void ServerCheck::taskEntry(void* shared) {
  {
    const std::unique_ptr<std::shared_ptr<ServerCheck>> check(static_cast<std::shared_ptr<ServerCheck>*>(shared));
    (*check)->outcome.store((*check)->run());
  }
  vTaskDelete(nullptr);
}

ServerCheckResult ServerCheck::run() {
  uint32_t destination = parseIpv4(server.host);
  if (destination == 0) destination = lookUpName(server.host.c_str()).address;
  if (destination == 0) return ServerCheckResult::NameUnknown;
  found.store(destination);
  ServerCheckResult answer = ServerCheckResult::NoAnswer;
  for (int attempt = 0; attempt < CONNECT_ATTEMPTS && answer == ServerCheckResult::NoAnswer; ++attempt) {
    answer = tryConnection(destination, server.port);
  }
  return answer;
}

}  // namespace tailscale
