// Leave license storage and device identity outside this state integration test.
struct License_Mgnt {
  bool rebootRequested = false;
  void warningEffectBeforeReboot();
};
#define LM_UM_DEBUGLN(...)
#define FX_MODE_BLINK 1
#include "license_production.inc"
#undef LM_UM_DEBUGLN

// Exercise both a selected main segment and a main segment outside the selection.
static void testLicenseWarning() {
  for (unsigned mainIndex : {0u, 1u}) {
    reset();
    strip.main = mainIndex;
    strip.segments[1].selected = mainIndex == 0;
    strip.segments[1].colors[0] = RGBW32(1,2,3,11);
    strip.segments[1].mode = 7;
    const Segment& other = strip.segments[1 - mainIndex];
    const auto oldColor = other.colors[0];
    const auto oldMode = other.mode;
    KnxIpUsermod knx;
    configure(knx);
    prime(knx);
    License_Mgnt trial;
    trial.warningEffectBeforeReboot();
    const Segment& main = strip.getMainSegment();
    check(trial.rebootRequested && main.colors[0] == RGBW32(255,0,0,100) && main.mode == FX_MODE_BLINK,
          "trial warning survives WLED state update and requests reboot");
    check(other.colors[0] == oldColor && other.mode == oldMode && bri == 100,
          "trial warning leaves the other segment and global brightness unchanged");
    check(notifiedColor[0] == 255 && notifiedColor[3] == 100 && notifiedEffect == FX_MODE_BLINK &&
          interfaceUpdateCallMode == CALL_MODE_DIRECT_CHANGE, "WLED notifies the main segment warning");
    knx.scheduleStatePublish();
    flush(knx);
    check(payload(knx.GA_OUT_RGBW,{255,0,0,100,0,0}) && payload(knx.GA_OUT_FX,{FX_MODE_BLINK}),
          "KNX feedback carries the warning RGBW and effect");
  }
}
#undef FX_MODE_BLINK
