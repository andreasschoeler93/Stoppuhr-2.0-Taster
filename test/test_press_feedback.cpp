#include "../src/press_feedback.h"

constexpr bool feedbackDurationAndReadiness() {
  PressFeedback feedback;
  feedback.begin(PressFeedback::Kind::START, 123);
  if (!feedback.active() || feedback.visible() || feedback.pressUs() != 123) return false;
  feedback.shown(100);
  if (feedback.canDismiss(1099, true) || feedback.canDismiss(5000, false)) return false;
  if (!feedback.canDismiss(1100, true)) return false;
  feedback.clear();
  return !feedback.active() && !feedback.canDismiss(2000, true);
}

constexpr bool repeatedPressAndInterruption() {
  PressFeedback feedback;
  feedback.begin(PressFeedback::Kind::START, 1);
  feedback.shown(100);
  feedback.begin(PressFeedback::Kind::STOP, 2);
  if (feedback.visible() || feedback.kind() != PressFeedback::Kind::STOP) return false;
  feedback.shown(500);
  feedback.hidden();
  if (feedback.canDismiss(2000, true)) return false;
  feedback.shown(2000);
  return !feedback.canDismiss(2999, true) && feedback.canDismiss(3000, true);
}

constexpr bool millisRollover() {
  PressFeedback feedback;
  feedback.begin(PressFeedback::Kind::PRESS, 1);
  feedback.shown(UINT32_MAX - 499);
  return !feedback.canDismiss(499, true) && feedback.canDismiss(500, true);
}

constexpr bool laneFeedback() {
  using Kind = PressFeedback::Kind;
  using Result = PressFeedback::LaneResult;
  if (PressFeedback::laneOnlineKind(true, false, false) != Kind::START_WAITING ||
      PressFeedback::laneOnlineKind(false, true, false) != Kind::START_PENDING ||
      PressFeedback::laneOnlineKind(false, true, true) != Kind::STOP_PENDING ||
      PressFeedback::laneOnlineKind(false, false, false) != Kind::PRESS) return false;
  if (PressFeedback::laneReceipt("run_not_started", false) != Result::START_WAITING ||
      PressFeedback::laneReceipt("next_run_not_started", false) != Result::START_WAITING ||
      PressFeedback::laneReceipt("stop_lockout", false) != Result::START_PHASE ||
      PressFeedback::laneReceipt("start_deviation", false) != Result::START_PHASE ||
      PressFeedback::laneReceipt(nullptr, true) != Result::STOP ||
      PressFeedback::laneReceipt("empty_lane", true) != Result::UNKNOWN ||
      PressFeedback::laneReceipt(nullptr, false) != Result::UNKNOWN) return false;
  PressFeedback feedback;
  feedback.begin(Kind::START_PENDING, 42);
  feedback.shown(100);
  feedback.updateKind(Kind::STOP);
  if (feedback.visible() || feedback.pressUs() != 42) return false;
  feedback.shown(200);
  feedback.updateKind(Kind::STOP);
  return feedback.visible() && !feedback.canDismiss(1199, true) && feedback.canDismiss(1200, true);
}

static_assert(feedbackDurationAndReadiness(), "feedback waits for time and a complete view");
static_assert(repeatedPressAndInterruption(), "new presses and priority screens restart visibility");
static_assert(millisRollover(), "feedback duration survives millis rollover");
static_assert(laneFeedback(), "lane feedback follows the Pi receipt and remains visible");
