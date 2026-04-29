#include "device/sensor_audio.h"

#include <Arduino.h>

namespace ares {

namespace {

bool dummyBurstActive(const uint32_t nowMs) {
  const uint32_t cycleMs = nowMs % 3200U;
  if (cycleMs < 600U || cycleMs > 2600U) {
    return false;
  }

  return ((cycleMs - 600U) / 120U) % 2U == 0U;
}

}  // namespace

AudioSensor* AudioSensor::activeInstance_ = nullptr;

AudioSensor::AudioSensor(const SensorConfig& config) : config_(config) {}

bool AudioSensor::begin(const int digitalPin, const uint32_t nowMs) {
  if (interruptAttached_ && digitalPin_ >= 0) {
    detachInterrupt(digitalPin_);
    interruptAttached_ = false;
  }

  digitalPin_ = digitalPin;
  if (!config_.useDummyAudioData && digitalPin_ >= 0) {
    pinMode(digitalPin_, INPUT_PULLUP);
    activeInstance_ = this;
    const int interruptMode = config_.audioDigitalActiveLow ? FALLING : RISING;
    attachInterrupt(digitalPin_, AudioSensor::handleInterrupt, interruptMode);
    interruptAttached_ = true;
  }
  resetDetectionWindow(nowMs);
  return config_.useDummyAudioData || digitalPin_ >= 0;
}

AudioReading AudioSensor::sample(const uint32_t nowMs) {
  AudioReading reading;
  if (!config_.useDummyAudioData && digitalPin_ < 0) {
    return reading;
  }

  const int activeState = config_.audioDigitalActiveLow ? LOW : HIGH;
  const int idleState = config_.audioDigitalActiveLow ? HIGH : LOW;
  reading.threshold = activeState;

  if (config_.useDummyAudioData) {
    reading.detected = dummyBurstActive(nowMs);
    reading.raw = reading.detected ? activeState : idleState;
    reading.baseline = 0.5F;
    reading.sigma = reading.detected ? 0.8F : 0.2F;
  } else {
    reading.raw = digitalRead(digitalPin_);
    reading.detected =
        config_.audioDigitalActiveLow ? reading.raw == LOW : reading.raw == HIGH;
  }

  uint32_t interruptPeaks = 0;
  if (!config_.useDummyAudioData) {
    noInterrupts();
    interruptPeaks = pendingInterruptPeaks_;
    pendingInterruptPeaks_ = 0;
    interrupts();
  }

  for (uint32_t peak = 0; peak < interruptPeaks; ++peak) {
    appendPeak(nowMs);
    lastPeakAtMs_ = nowMs;
    reading.peakDetected = true;
  }

  const bool newTrigger = interruptPeaks == 0 && reading.detected && !lastDetected_;
  if (newTrigger && nowMs - lastPeakAtMs_ >= config_.audioPeakDebounceMs) {
    appendPeak(nowMs);
    lastPeakAtMs_ = nowMs;
    reading.peakDetected = true;
  }
  lastDetected_ = reading.detected;

  reading.peakCountWindow = countPeaksInWindow(nowMs);
  return reading;
}

void AudioSensor::updateConfig(const SensorConfig& config, const uint32_t nowMs) {
  config_ = config;
  if (interruptAttached_ && digitalPin_ >= 0 && !config_.useDummyAudioData) {
    detachInterrupt(digitalPin_);
    const int interruptMode = config_.audioDigitalActiveLow ? FALLING : RISING;
    attachInterrupt(digitalPin_, AudioSensor::handleInterrupt, interruptMode);
  }
  resetDetectionWindow(nowMs);
}

void AudioSensor::handleInterrupt() {
  AudioSensor* sensor = activeInstance_;
  if (sensor == nullptr) {
    return;
  }

  const uint32_t nowUs = micros();
  const uint32_t debounceUs = sensor->config_.audioPeakDebounceMs * 1000U;
  if (nowUs - sensor->lastInterruptAtUs_ < debounceUs) {
    return;
  }

  sensor->lastInterruptAtUs_ = nowUs;
  sensor->pendingInterruptPeaks_ += 1;
}

void AudioSensor::resetDetectionWindow(const uint32_t nowMs) {
  (void)nowMs;
  lastPeakAtMs_ = 0;
  lastDetected_ = false;
  noInterrupts();
  pendingInterruptPeaks_ = 0;
  lastInterruptAtUs_ = 0;
  interrupts();
  recentPeaks_.fill(0);
  nextPeakIndex_ = 0;
}

void AudioSensor::appendPeak(const uint32_t nowMs) {
  recentPeaks_[nextPeakIndex_] = nowMs;
  nextPeakIndex_ = (nextPeakIndex_ + 1) % recentPeaks_.size();
}

uint8_t AudioSensor::countPeaksInWindow(const uint32_t nowMs) const {
  uint8_t count = 0;
  for (const uint32_t timestamp : recentPeaks_) {
    if (timestamp == 0) {
      continue;
    }

    if (nowMs - timestamp <= config_.audioWindowMs) {
      ++count;
    }
  }

  return count;
}

}  // namespace ares
