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

static_assert(feedbackDurationAndReadiness(), "feedback waits for time and a complete view");
static_assert(repeatedPressAndInterruption(), "new presses and priority screens restart visibility");
static_assert(millisRollover(), "feedback duration survives millis rollover");
