#include "TailscaleListActivity.h"

#include "components/UITheme.h"

namespace fui = freeink::ui;

namespace tailscale {

namespace {
constexpr int VALUE_INSET = 8;
constexpr int MAX_LABEL_LINES = 2;
constexpr int MAX_SUBTITLE_LINES = 3;
}  // namespace

void TailscaleListActivity::showList(UiScreen& screen, const fui::ListItem* rows) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  fui::ListProps props;
  props.items = rows;
  props.count = static_cast<uint16_t>(listCount());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.valueInset = VALUE_INSET;
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = MAX_LABEL_LINES;
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.maxLines = MAX_SUBTITLE_LINES;
  syncListViewport(screen, props);
  screen.list(props);
}

}  // namespace tailscale
