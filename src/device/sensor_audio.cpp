#include "device/sensor_audio.h"

#include <Arduino.h>

#include <algorithm>
#include <cmath>

namespace ares {

AudioSensor::AudioSensor(const SensorConfig& config) : config_(config) {}

bool AudioSensor::begin(const int analogPin, const uint32_t nowMs) {
  analogPin_ = analogPin;
  pinMode(analogPin_, INPUT);
  analogReadResolution(12);
  resetCalibration(nowMs);
  return analogPin_ >= 0;
}

AudioReading AudioSensor::sample(const uint32_t nowMs) {
  AudioReading reading;
  if (analogPin_ < 0) {
    return reading;
  }

  reading.raw = analogRead(analogPin_);
  if (!calibrated_) {
    ++calibrationSamples_;
    const float delta = static_cast<float>(reading.raw) - mean_;
    mean_ += delta / static_cast<float>(calibrationSamples_);
    const float meanDelta = static_cast<float>(reading.raw) - mean_;
    m2_ += delta * meanDelta;

    if (nowMs - calibrationStartedAtMs_ >= config_.audioCalibrationMs &&
        calibrationSamples_ > 1) {
      calibrated_ = true;
    }
  }

  const float variance =
      calibrationSamples_ > 1 ? m2_ / static_cast<float>(calibrationSamples_ - 1) : 0.0F;
  const float sigma = std::sqrt(std::max(variance, 0.0F));
  const int adaptiveThreshold = static_cast<int>(
      mean_ + std::max<float>(static_cast<float>(config_.audioMinThreshold),
                              sigma * config_.audioSigmaMultiplier));

  if (calibrated_ && reading.raw >= adaptiveThreshold &&
      nowMs - lastPeakAtMs_ >= config_.audioPeakDebounceMs) {
    appendPeak(nowMs);
    lastPeakAtMs_ = nowMs;
    reading.peakDetected = true;
  }

  reading.calibrated = calibrated_;
  reading.baseline = mean_;
  reading.sigma = sigma;
  reading.threshold = adaptiveThreshold;
  reading.peakCountWindow = countPeaksInWindow(nowMs);
  return reading;
}

void AudioSensor::updateConfig(const SensorConfig& config, const uint32_t nowMs) {
  config_ = config;
  resetCalibration(nowMs);
}

void AudioSensor::resetCalibration(const uint32_t nowMs) {
  calibrationStartedAtMs_ = nowMs;
  lastPeakAtMs_ = 0;
  calibrated_ = false;
  calibrationSamples_ = 0;
  mean_ = 0.0F;
  m2_ = 0.0F;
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
