// The state machine and the key parser: pure logic, no fakes needed.
#include <AuthKey.h>
#include <ConnectionMachine.h>

#include <string>

#include "support.h"

using namespace tailscale;

namespace {

constexpr uint32_t ADDRESS = 0x64400001;

bool is(const ConnectionMachine& machine, const ConnectionState state,
        const ConnectionError error = ConnectionError::None, const uint32_t address = 0) {
  return machine.status() == ConnectionStatus{state, error, address};
}

void testNormalLife() {
  ConnectionMachine m;
  check(is(m, ConnectionState::Off), "starts off");
  m.linkChanged(LinkState::Connected, ADDRESS);
  m.requestStop();
  m.fail(ConnectionError::LinkFailed);
  m.stopped();
  check(is(m, ConnectionState::Off), "events are ignored while off");

  check(m.begin() && is(m, ConnectionState::Connecting), "begin");
  check(!m.begin(), "begin twice is refused");
  m.linkChanged(LinkState::Connected, 0);
  check(is(m, ConnectionState::Connecting), "not connected without an address");
  m.linkChanged(LinkState::Reconnecting, 0);
  check(is(m, ConnectionState::Connecting), "retries before the first connection stay Connecting");
  m.linkChanged(LinkState::Connected, ADDRESS);
  check(is(m, ConnectionState::Connected, ConnectionError::None, ADDRESS), "connected");
  m.linkChanged(LinkState::Connecting, 0);
  check(is(m, ConnectionState::Reconnecting), "a drop hides the address");
  m.linkChanged(LinkState::Connected, ADDRESS);
  check(is(m, ConnectionState::Connected, ConnectionError::None, ADDRESS), "recovers");
  m.requestStop();
  check(is(m, ConnectionState::Stopping) && !m.begin(), "stopping");
  m.linkChanged(LinkState::Connected, ADDRESS);
  check(is(m, ConnectionState::Stopping), "a late link event does not undo the stop");
  m.stopped();
  check(is(m, ConnectionState::Off), "off again");
}

void testErrors() {
  const struct {
    LinkState link;
    ConnectionError error;
  } cases[] = {{LinkState::KeyRejected, ConnectionError::KeyRejected},
               {LinkState::LoginRequired, ConnectionError::RegistrationExpired},
               {LinkState::Failed, ConnectionError::LinkFailed}};
  for (const auto& c : cases) {
    ConnectionMachine m;
    m.begin();
    m.linkChanged(c.link, 0);
    check(is(m, ConnectionState::Stopping, c.error), "an error stops the tunnel");
    m.requestStop();
    m.stopped();
    check(is(m, ConnectionState::Failed, c.error), "the error stays visible");
    check(m.begin() && is(m, ConnectionState::Connecting), "retry clears the error");
  }
}

void testKeyParser() {
  check(parseAuthKey("tskey-auth-sample-only-123") == "tskey-auth-sample-only-123", "plain key");
  check(parseAuthKey("\xEF\xBB\xBF  tskey-auth-example \r\n\r\n") == "tskey-auth-example", "Windows Notepad file");
  check(parseAuthKey("hskey-auth-example") == "hskey-auth-example", "Headscale key");
  for (const char* bad : {"", " \r\n", "tskey-auth-", "tskey-api-example", "tskey-client-example", "example",
                          "tskey-auth-one tskey-auth-two", "tskey-auth-ex\"ample", "key: tskey-auth-example"}) {
    check(parseAuthKey(bad).empty(), bad);
  }
  const std::string longest = "tskey-auth-" + std::string(MAX_AUTH_KEY_LENGTH - 11, 'k');
  check(parseAuthKey(longest) == longest, "longest key");
  check(parseAuthKey(longest + "k").empty(), "too long");
  check(isBlank("") && isBlank(" \r\n\t") && !isBlank(" x "), "blank text");
}

void testStopFailed() {
  ConnectionMachine m;
  m.stopFailed();
  check(is(m, ConnectionState::Off), "ignored while off");
  m.begin();
  m.fail(ConnectionError::Cancelled);
  m.stopFailed();
  check(is(m, ConnectionState::Failed, ConnectionError::StopFailed), "replaces the earlier reason");
  check(!m.begin() && is(m, ConnectionState::Failed, ConnectionError::StopFailed), "final until a restart");
}

// The reader's web page is served only after this.
void testTunnelEnded() {
  for (const ConnectionState state :
       {ConnectionState::Connecting, ConnectionState::Connected, ConnectionState::Reconnecting,
        ConnectionState::Stopping, ConnectionState::WaitingForSignIn}) {
    check(!ConnectionStatus{state, ConnectionError::None, 0}.tunnelEnded(), "a tunnel may still be there");
  }
  check(ConnectionStatus{}.tunnelEnded(), "off");
  check(ConnectionStatus{ConnectionState::Failed, ConnectionError::Cancelled, 0}.tunnelEnded(), "over after an error");
  check(!ConnectionStatus{ConnectionState::Failed, ConnectionError::StopFailed, 0}.tunnelEnded(),
        "MicroLink may still be running");
}

}  // namespace

int main() {
  testTunnelEnded();
  testNormalLife();
  testErrors();
  testStopFailed();
  testKeyParser();
  return finishTests("logic");
}
