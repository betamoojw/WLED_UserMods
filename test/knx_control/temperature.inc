#include <cmath>

// Only sensor readings are simulated; production code decides what to send.
static float espReading, dallasReading;

// Supply the onboard sensor reading.
bool KnxIpUsermod::readEspInternalTempC(float& outC) const {
  outC = espReading;
  return true;
}

// Allow the external probe to be absent during a reconnect.
bool KnxIpUsermod::readDallasTempC(float& outC) const {
  outC = dallasReading;
  return !std::isnan(outC);
}

#include "temperature_production.inc"

// Check the embedded DPT 1 alarm bit in a captured GroupValueWrite.
static bool alarmPacket(uint16_t ga, bool on) {
  const auto* data = packet(ga);
  return data && data->size() == 17 && data->back() == (on ? 0x81 : 0x80);
}

// Exercise failures, hysteresis and reconnect refresh through the production publisher.
static void testTemperature() {
  reset();
  KnxIpUsermod m;
  m.enabled = true;
  m.GA_OUT_INT_TEMP = 0x1201;
  m.GA_OUT_TEMP = 0x1202;
  m.GA_OUT_INT_TEMP_ALARM = 0x1203;
  m.GA_OUT_TEMP_ALARM = 0x1204;
  KNX.addGroupObject(m.GA_OUT_INT_TEMP_ALARM, DptMain::DPT_1xx, true, false);
  KNX.addGroupObject(m.GA_OUT_TEMP_ALARM, DptMain::DPT_1xx, true, false);
  espReading = 79.99f;
  dallasReading = 25;
  failSend = true;
  m.scheduleStatePublish();
  flush(m);
  check(m._txScheduled && sentDatagrams.empty(), "temperature send failure reaches scheduler");
  failSend = false;
  testMillis = m._nextTxAt;
  m.processPendingState();
  check(!m._txScheduled && packet(m.GA_OUT_INT_TEMP) &&
        payload(m.GA_OUT_TEMP,{0x41,0xC8,0,0}), "unchanged temperatures retry in DPT 14 format");
  sentDatagrams.clear();
  espReading = 80; // Cross the threshold within the temperature reporting tolerance.
  failSend = true;
  check(!m.publishTemperatureIfChanged(false), "alarm failure is independent of temperature reporting");
  failSend = false;
  espReading = 79.99f;
  check(m.publishTemperatureIfChanged(false) && alarmPacket(m.GA_OUT_INT_TEMP_ALARM,true) &&
        sentDatagrams.size() == 1, "failed trip retries alone inside the hysteresis band");
  sentDatagrams.clear();
  espReading = 79;
  check(m.publishTemperatureIfChanged(false) && alarmPacket(m.GA_OUT_INT_TEMP_ALARM,false),
        "alarm clears at the hysteresis boundary");
  sentDatagrams.clear();
  m.dallasTempAlarmMaxC = 25;
  check(m.publishTemperatureIfChanged(false) && alarmPacket(m.GA_OUT_TEMP_ALARM,true),
        "Dallas alarm uses its own threshold");
  sentDatagrams.clear();
  m.tempAlarmHystC = 0;
  check(m.publishTemperatureIfChanged(false) && sentDatagrams.empty(),
        "zero hysteresis keeps an alarm active at the exact threshold");
  m.dallasTempAlarmMaxC = -100;
  failSend = true;
  check(!m.publishTemperatureIfChanged(false), "failed disabled-alarm clear is pending");
  failSend = false;
  check(m.publishTemperatureIfChanged(false) && alarmPacket(m.GA_OUT_TEMP_ALARM,false) &&
        sentDatagrams.size() == 1, "disabled-alarm clear retries without repeating temperature");
  sentDatagrams.clear();
  dallasReading = NAN;
  failSend = true;
  check(!m.publishTemperatureIfChanged(true), "failed reconnect refresh is pending");
  failSend = false;
  check(m.publishTemperatureIfChanged(false) && packet(m.GA_OUT_INT_TEMP) &&
        alarmPacket(m.GA_OUT_INT_TEMP_ALARM,false), "reconnect retries unchanged temperature and alarm");
  sentDatagrams.clear();
  dallasReading = 25;
  check(m.publishTemperatureIfChanged(false) && packet(m.GA_OUT_TEMP) && alarmPacket(m.GA_OUT_TEMP_ALARM,false) &&
        sentDatagrams.size() == 2, "recovered sensor publishes its own pending refresh");
  sentDatagrams.clear();
  check(m.publishTemperatureIfChanged(false) && sentDatagrams.empty(), "successful refresh stops retries");
  dallasReading = 30;
  failAddress = m.GA_OUT_TEMP;
  m.requestStateRefresh(); flush(m);
  failAddress = 0; dallasReading = NAN; sentDatagrams.clear();
  testMillis += 1000; m.processPendingState();
  check(!m._txScheduled && sentDatagrams.empty(), "missing probe does not trigger constant retries");
  dallasReading = 30;
  testMillis += 60000; m.scheduleStatePublish(); flush(m);
  check(sentDatagrams.size() == 1 && payload(m.GA_OUT_TEMP,{0x41,0xF0,0,0}), "probe recovers while lights remain unchanged");
  sentDatagrams.clear(); m.GA_OUT_TEMP = 0; m.dallasTempAlarmMaxC = 28;
  check(m.publishTemperatureIfChanged(false) && alarmPacket(m.GA_OUT_TEMP_ALARM,true) && sentDatagrams.size() == 1,
        "alarm-only address is independent of temperature output");
}
