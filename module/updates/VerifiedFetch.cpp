#include "VerifiedFetch.h"

#include <Logging.h>
#include <TlsMemory.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>

#include <cstring>
#include <memory>
#include <new>

#include "CrosscaleVersion.h"
#include "network/WifiPowerSaveGuard.h"

namespace updates {

namespace {

constexpr int TIMEOUT_MS = 30000;
constexpr int MAX_REDIRECTS = 5;
constexpr int HEADER_BUFFER_SIZE = 4096;  // GitHub redirects to signed addresses of about 1 KB
constexpr size_t CHUNK_SIZE = 4096;
constexpr int STATUS_OK = 200;
constexpr int STATUS_NOT_FOUND = 404;
constexpr char HTTPS[] = "https://";

using Client = std::unique_ptr<esp_http_client, decltype(&esp_http_client_cleanup)>;

// Sends the request and follows redirects. Returns the last HTTP status, or 0.
int request(esp_http_client_handle_t client) {
  for (int redirects = 0; redirects <= MAX_REDIRECTS; ++redirects) {
    const esp_err_t opened = esp_http_client_open(client, 0);
    if (opened != ESP_OK) {
      LOG_ERR("UPD", "No verified connection: %s", esp_err_to_name(opened));
      return 0;
    }
    if (esp_http_client_fetch_headers(client) < 0) return 0;
    const int status = esp_http_client_get_status_code(client);
    if (status < 300 || status >= 400) return status;
    const esp_err_t redirected = esp_http_client_set_redirection(client);  // Refuses to leave HTTPS
    if (redirected != ESP_OK) {
      LOG_ERR("UPD", "Redirect refused: %s", esp_err_to_name(redirected));
      return 0;
    }
    esp_http_client_close(client);
  }
  LOG_ERR("UPD", "Too many redirects");
  return 0;
}

FetchResult readBody(esp_http_client_handle_t client,
                     const std::function<bool(const uint8_t* data, size_t size)>& onData) {
  const std::unique_ptr<uint8_t[]> chunk(new (std::nothrow) uint8_t[CHUNK_SIZE]);
  if (!chunk) return FetchResult::Failed;
  int size;
  while ((size = esp_http_client_read(client, reinterpret_cast<char*>(chunk.get()), CHUNK_SIZE)) > 0) {
    if (!onData(chunk.get(), size)) return FetchResult::Stopped;
  }
  return size == 0 && esp_http_client_is_complete_data_received(client) ? FetchResult::Ok : FetchResult::Failed;
}

}  // namespace

FetchResult fetchVerified(const char* url, const std::function<bool(const uint8_t* data, size_t size)>& onData) {
  if (strncmp(url, HTTPS, strlen(HTTPS)) != 0) return FetchResult::Failed;
  const WifiPowerSaveGuard fullSpeed;
  if (!tailscale::useExternalMemoryForTls()) return FetchResult::Failed;
  esp_http_client_config_t config = {};
  config.url = url;
  config.user_agent = "Crosscale/" CROSSCALE_VERSION;  // GitHub refuses requests without one
  config.timeout_ms = TIMEOUT_MS;
  config.disable_auto_redirect = true;
  config.buffer_size = HEADER_BUFFER_SIZE;
  config.buffer_size_tx = HEADER_BUFFER_SIZE;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  const Client client(esp_http_client_init(&config), esp_http_client_cleanup);
  if (!client) return FetchResult::Failed;

  const int status = request(client.get());
  if (status == STATUS_NOT_FOUND) return FetchResult::NotFound;
  if (status != STATUS_OK) {
    LOG_ERR("UPD", "Request failed, HTTP status %d", status);
    return FetchResult::Failed;
  }
  return readBody(client.get(), onData);
}

}  // namespace updates
