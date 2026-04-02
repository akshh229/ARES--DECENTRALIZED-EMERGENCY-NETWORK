#include "core/detection_engine.h"

#include <algorithm>

namespace ares {

namespace {

int stateRank(const SystemState state) {
  return static_cast<int>(state);
}

SystemState stateForScore(const int score) {
  if (score >= 70) {
    return SystemState::Alert;
  }

  if (score >= 30) {
    return SystemState::Watch;
  }

  return SystemState::Normal;
}

}  // namespace

DetectionEngine::DetectionEngine(DetectionConfig config) : config_(std::move(config)) {}

void DetectionEngine::updateConfig(const DetectionConfig& config) {
  config_ = config;
}

DetectionResult DetectionEngine::evaluate(const SensorSnapshot& snapshot) {
  DetectionResult result {};

  if (snapshot.thermalValid) {
    if (snapshot.tempDeltaC >= config_.tempWatchDeltaC) {
      weakThermalStreak_ = std::min<uint8_t>(weakThermalStreak_ + 1, 255);
    } else {
      weakThermalStreak_ = 0;
    }

    if (snapshot.tempDeltaC >= config_.tempAlertDeltaC) {
      strongThermalStreak_ = std::min<uint8_t>(strongThermalStreak_ + 1, 255);
    } else {
      strongThermalStreak_ = 0;
    }
  } else {
    weakThermalStreak_ = 0;
    strongThermalStreak_ = 0;
  }

  result.thermalStrongEvidence = strongThermalStreak_ >= config_.thermalStrongSamples;
  result.thermalWeakEvidence =
      weakThermalStreak_ >= config_.thermalWeakSamples && !result.thermalStrongEvidence;
  result.audioClusterEvidence =
      snapshot.audioCalibrated && snapshot.audioPeakCount >= config_.audioClusterPeaks;

  const bool anyEvidence =
      result.thermalWeakEvidence || result.thermalStrongEvidence || result.audioClusterEvidence;

  if (anyEvidence) {
    if (anomalyStartMs_ == 0) {
      anomalyStartMs_ = snapshot.sampledAtMs;
    }

    lastElevatedAtMs_ = snapshot.sampledAtMs;
  } else {
    anomalyStartMs_ = 0;
  }

  result.anomalyActiveMs =
      anomalyStartMs_ == 0 ? 0 : snapshot.sampledAtMs - anomalyStartMs_;
  result.lastElevatedAtMs = lastElevatedAtMs_;
  result.sustainedEvidence =
      anomalyStartMs_ != 0 && result.anomalyActiveMs >= config_.sustainedAnomalyMs;
  result.combinedEvidence =
      (result.thermalWeakEvidence || result.thermalStrongEvidence) && result.audioClusterEvidence;

  if (result.thermalStrongEvidence) {
    result.confidenceScore += config_.thermalStrongScore;
  } else if (result.thermalWeakEvidence) {
    result.confidenceScore += config_.thermalWeakScore;
  }

  if (result.audioClusterEvidence) {
    result.confidenceScore += config_.audioClusterScore;
  }

  if (result.sustainedEvidence) {
    result.confidenceScore += config_.sustainedScore;
  }

  if (result.combinedEvidence) {
    result.confidenceScore += config_.combinedScore;
  }

  SystemState candidateState = stateForScore(result.confidenceScore);
  if (stateRank(candidateState) < stateRank(currentState_) &&
      snapshot.sampledAtMs - lastElevatedAtMs_ < config_.deEscalationCooldownMs) {
    candidateState = currentState_;
  }

  if (candidateState == currentState_) {
    pendingState_ = currentState_;
    pendingCycles_ = 0;
  } else {
    if (pendingState_ != candidateState) {
      pendingState_ = candidateState;
      pendingCycles_ = 1;
    } else {
      pendingCycles_ = std::min<uint8_t>(pendingCycles_ + 1, 255);
    }

    if (pendingCycles_ >= config_.stateChangeConfirmCycles) {
      currentState_ = candidateState;
      pendingState_ = currentState_;
      pendingCycles_ = 0;
      result.stateChanged = true;
    }
  }

  result.state = currentState_;
  return result;
}

SystemState DetectionEngine::currentState() const {
  return currentState_;
}

}  // namespace ares
