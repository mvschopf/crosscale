#pragma once

#include "activities/UiListActivity.h"

namespace tailscale {

// A list screen with the margins and text style that our lists share.
class TailscaleListActivity : public UiListActivity {
 protected:
  using UiListActivity::UiListActivity;

  // Shows the first listCount() of `rows`.
  void showList(UiScreen& screen, const freeink::ui::ListItem* rows);
};

}  // namespace tailscale
