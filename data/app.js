(function () {
  "use strict";

  const POLL_INTERVAL_MS = 250;
  const HIDDEN_POLL_INTERVAL_MS = 1200;
  const TOAST_DURATION_MS = 3200;
  const EVIDENCE_SCORES = {
    thermalWeak: 30,
    thermalStrong: 70,
    audioCluster: 70,
    sustained: 15,
    combined: 15,
  };
  const TEAM_STEPS = ["pending", "requested", "enroute", "onsite"];
  const DRONE_STEPS = ["pending", "requested", "airborne", "delivering", "complete"];

  const faultLabels = {
    thermal_sensor_missing: "Thermal sensor is not detected on the I2C bus.",
    thermal_read_failed: "Thermal sampling failed or returned an invalid value.",
    audio_calibrating: "Legacy audio calibration flag is active in the current session.",
    filesystem_mount_failed: "LittleFS failed to mount. Dashboard assets may be unavailable.",
  };

  function byId() {
    for (let index = 0; index < arguments.length; index += 1) {
      const element = document.getElementById(arguments[index]);
      if (element) {
        return element;
      }
    }

    return null;
  }

  const eventBadgeMap = {
    boot: { label: "BOOT", className: "badge-info" },
    state_transition: { label: "STATE", className: "badge-watch" },
    alert_acknowledged: { label: "ACK", className: "badge-ack" },
    manual_check: { label: "NOTE", className: "badge-manual" },
    config_updated: { label: "CONF", className: "badge-config" },
    fault_raised: { label: "FAULT", className: "badge-fault" },
    fault_cleared: { label: "CLEAR", className: "badge-info" },
    dispatch_update: { label: "MOVE", className: "badge-dispatch" },
  };

  const ui = {
    body: document.body,
    main: byId("mainContent"),
    statusAnnouncer: byId("statusAnnouncer"),
    actionFeedback: byId("actionFeedback"),
    connLostOverlay: byId("connLostOverlay"),
    connDot: byId("connDot"),
    connLabel: byId("connLabel"),
    themeToggle: byId("themeToggle"),
    themeIconMoon: byId("themeIconMoon"),
    themeIconSun: byId("themeIconSun"),

    threatState: byId("threatState"),
    threatSummary: byId("threatSummary"),
    confidence: byId("confidence"),
    nodeId: byId("nodeId"),
    uptime: byId("uptime"),
    clients: byId("clients"),

    dispatchPanel: byId("dispatchPanel"),
    dispatchMode: byId("dispatchMode"),
    dispatchIncident: byId("dispatchIncident"),
    dispatchZone: byId("dispatchZone"),
    dispatchLastAnomaly: byId("dispatchLastAnomaly"),
    teamStatusLabel: byId("teamStatusLabel"),
    droneStatusLabel: byId("droneStatusLabel"),
    dispatchTeamBtn: byId("dispatchTeamBtn"),
    dispatchDroneBtn: byId("dispatchDroneBtn"),
    teamPending: byId("teamPending"),
    teamRequested: byId("teamRequested"),
    teamEnroute: byId("teamEnroute"),
    teamOnsite: byId("teamOnsite"),
    dronePending: byId("dronePending"),
    droneRequested: byId("droneRequested"),
    droneAirborne: byId("droneAirborne"),
    droneDelivering: byId("droneDelivering"),
    droneComplete: byId("droneComplete"),

    ambient: byId("ambient"),
    object: byId("object"),
    delta: byId("delta"),
    audioRaw: byId("audioRaw"),
    audioDetected: byId("audioDetected"),
    audioActiveLevel: byId("audioActiveLevel"),
    audioBaseline: byId("audioBaseline"),
    audioThreshold: byId("audioThreshold"),
    audioPeaks: byId("audioPeaks"),

    ssid: byId("ssid"),
    ip: byId("ip"),
    acked: byId("acked"),

    evThermalWeak: byId("evThermalWeak"),
    evThermalWeakScore: byId("evThermalWeakScore"),
    evThermalStrong: byId("evThermalStrong"),
    evThermalStrongScore: byId("evThermalStrongScore"),
    evAudioCluster: byId("evAudioCluster"),
    evAudioClusterScore: byId("evAudioClusterScore"),
    evSustained: byId("evSustained"),
    evSustainedScore: byId("evSustainedScore"),
    evCombined: byId("evCombined"),
    evCombinedScore: byId("evCombinedScore"),

    faultList: byId("faultList"),
    ackButton: byId("ackButton"),
    checkForm: byId("checkForm"),
    note: byId("note"),
    configForm: byId("configForm"),
    tempWatchC: byId("tempWatchC", "tempWatchDeltaC"),
    tempAlertC: byId("tempAlertC", "tempAlertDeltaC"),
    audioClusterPeaks: byId("audioClusterPeaks", "audioMinThreshold"),
    eventLog: byId("eventLog"),
  };

  const state = {
    inFlight: false,
    timerId: 0,
    toastTimerId: 0,
    systemState: "normal",
    lastConnectivityOk: true,
    failureCount: 0,
    currentUptimeMs: 0,
  };

  function formatStateLabel(value) {
    if (!value) {
      return "Unknown";
    }

    return String(value)
        .split("_")
        .map(function (part) {
          return part.charAt(0).toUpperCase() + part.slice(1);
        })
        .join(" ");
  }

  function formatTemperature(value, valid) {
    if (!valid || typeof value !== "number") {
      return "--";
    }

    return value.toFixed(1) + " C";
  }

  function formatUptime(ms) {
    const totalSeconds = Math.max(0, Math.floor((ms || 0) / 1000));
    const hours = Math.floor(totalSeconds / 3600);
    const minutes = Math.floor((totalSeconds % 3600) / 60);
    const seconds = totalSeconds % 60;

    if (hours > 0) {
      return hours + "h " + minutes + "m";
    }

    if (minutes > 0) {
      return minutes + "m " + seconds + "s";
    }

    return seconds + "s";
  }

  function formatRelativeFromUptime(currentUptimeMs, targetUptimeMs) {
    if (!targetUptimeMs) {
      return "--";
    }

    const diffMs = Math.max(0, (currentUptimeMs || 0) - targetUptimeMs);
    const diffSeconds = Math.floor(diffMs / 1000);

    if (diffSeconds < 5) {
      return "Just now";
    }

    if (diffSeconds < 60) {
      return diffSeconds + "s ago";
    }

    if (diffSeconds < 3600) {
      return Math.floor(diffSeconds / 60) + "m ago";
    }

    return Math.floor(diffSeconds / 3600) + "h ago";
  }

  function setText(element, value) {
    if (!element) {
      return;
    }

    element.textContent = value;
  }

  function clearChildren(element) {
    while (element.firstChild) {
      element.removeChild(element.firstChild);
    }
  }

  function announce(message) {
    ui.statusAnnouncer.textContent = "";
    window.setTimeout(function () {
      ui.statusAnnouncer.textContent = message;
    }, 20);
  }

  function showToast(message, tone) {
    window.clearTimeout(state.toastTimerId);
    ui.actionFeedback.hidden = false;
    ui.actionFeedback.className = "feedback-toast";
    if (tone === "success") {
      ui.actionFeedback.classList.add("is-success");
    } else if (tone === "error") {
      ui.actionFeedback.classList.add("is-error");
    }

    ui.actionFeedback.textContent = message;
    state.toastTimerId = window.setTimeout(function () {
      ui.actionFeedback.hidden = true;
      ui.actionFeedback.textContent = "";
      ui.actionFeedback.className = "feedback-toast";
    }, TOAST_DURATION_MS);
  }

  function setTheme(mode) {
    const lightMode = mode === "light";
    ui.body.classList.toggle("light-mode", lightMode);
    ui.themeIconMoon.hidden = lightMode;
    ui.themeIconSun.hidden = !lightMode;
    ui.themeToggle.setAttribute("aria-pressed", String(lightMode));
    try {
      window.localStorage.setItem("ares-theme", mode);
    } catch (error) {
      void error;
    }
  }

  function loadTheme() {
    try {
      const storedTheme = window.localStorage.getItem("ares-theme");
      setTheme(storedTheme === "light" ? "light" : "dark");
    } catch (error) {
      setTheme("dark");
      void error;
    }
  }

  function setConnectivity(ok) {
    ui.connDot.classList.toggle("is-offline", !ok);
    setText(ui.connLabel, ok ? "Node Linked" : "Node Offline");
    ui.connLostOverlay.hidden = ok;
    ui.connLostOverlay.setAttribute("aria-hidden", ok ? "true" : "false");

    if (state.lastConnectivityOk !== ok) {
      announce(ok ? "Connection to the ARES-Net node restored." : "Connection to the ARES-Net node lost.");
    }

    state.lastConnectivityOk = ok;
  }

  function setBusy(isBusy) {
    ui.main.setAttribute("aria-busy", String(isBusy));
  }

  function updateBodyState(systemState) {
    ui.body.classList.remove("state-normal", "state-watch", "state-alert");
    ui.body.classList.add("state-" + systemState);

    if (systemState !== state.systemState) {
      announce("Threat level changed to " + formatStateLabel(systemState) + ".");
    }

    state.systemState = systemState;
  }

  function buildThreatSummary(status, sensors) {
    const faults = status.faults || [];
    const evidence = status.evidence || {};
    const activeSignals = [];

    if (evidence.thermalStrong) {
      activeSignals.push("object temperature above the alert threshold");
    } else if (evidence.thermalWeak) {
      activeSignals.push("object temperature approaching the alert threshold");
    }

    if (evidence.audioCluster) {
      activeSignals.push("sound trigger input");
    }

    if (evidence.sustained) {
      activeSignals.push("sustained anomaly persistence");
    }

    if (faults.length > 0) {
      return "Monitoring with active device faults: " + faults.map(function (fault) {
        return formatStateLabel(fault.replace(/_/g, " "));
      }).join(", ") + ".";
    }

    if (status.state === "alert") {
      return activeSignals.length > 0
          ? "Alert held by " + activeSignals.join(", ") + ". Responders should verify the zone."
          : "Alert conditions are active. Verify the zone and coordinate field response.";
    }

    if (status.state === "watch") {
      return activeSignals.length > 0
          ? "Evidence is building from " + activeSignals.join(", ") + "."
          : "Watch mode is active while the node validates suspicious readings.";
    }

    if (!sensors.thermalValid) {
      return "Thermal data is unavailable. Sound-trigger monitoring remains active.";
    }

    return "Monitoring MLX90614 temperature and LM393 sound-trigger evidence from the current field node.";
  }

  function updateThreat(status, sensors) {
    updateBodyState(status.state || "normal");
    setText(ui.threatState, formatStateLabel(status.state));
    setText(ui.threatSummary, buildThreatSummary(status, sensors));
    setText(ui.confidence, String(status.confidenceScore || 0));
    setText(ui.nodeId, status.nodeId || "--");
    setText(ui.uptime, formatUptime(status.uptimeMs || 0));
    setText(ui.clients, String(status.clientCount || 0));
  }

  function updateNodeStatus(status) {
    setText(ui.ssid, status.ssid || "--");
    setText(ui.ip, status.ip || "--");
    setText(ui.acked, status.acked ? "Yes" : "No");

    if (status.state === "alert" && !status.acked) {
      ui.ackButton.disabled = false;
      setText(ui.ackButton, "Acknowledge Alert");
    } else if (status.state === "alert" && status.acked) {
      ui.ackButton.disabled = true;
      setText(ui.ackButton, "Alert Acknowledged");
    } else {
      ui.ackButton.disabled = true;
      setText(ui.ackButton, "No Active Alert");
    }
  }

  function updateSensors(sensors) {
    setText(ui.ambient, formatTemperature(sensors.ambientC, sensors.thermalValid));
    setText(ui.object, formatTemperature(sensors.objectC, sensors.thermalValid));
    setText(ui.delta, formatTemperature(sensors.tempDeltaC, sensors.thermalValid));
    setText(ui.audioRaw, String(sensors.audioRaw != null ? sensors.audioRaw : 0));
    setText(ui.audioDetected, sensors.audioDetected ? "Detected" : "Quiet");
    setText(ui.audioActiveLevel, Number(sensors.audioThreshold) === 0 ? "LOW" : "HIGH");
    setText(ui.audioBaseline, Number(sensors.audioBaseline || 0).toFixed(1));
    setText(ui.audioThreshold, String(sensors.audioThreshold != null ? sensors.audioThreshold : 0));
    setText(ui.audioPeaks, String(sensors.audioPeakCount != null ? sensors.audioPeakCount : 0));
  }

  function updateEvidence(evidence) {
    function apply(bar, label, active, maxScore) {
      const score = active ? maxScore : 0;
      bar.style.width = (score / maxScore) * 100 + "%";
      setText(label, String(score));
    }

    apply(ui.evThermalWeak, ui.evThermalWeakScore, !!evidence.thermalWeak, EVIDENCE_SCORES.thermalWeak);
    apply(ui.evThermalStrong, ui.evThermalStrongScore, !!evidence.thermalStrong, EVIDENCE_SCORES.thermalStrong);
    apply(ui.evAudioCluster, ui.evAudioClusterScore, !!evidence.audioCluster, EVIDENCE_SCORES.audioCluster);
    apply(ui.evSustained, ui.evSustainedScore, !!evidence.sustained, EVIDENCE_SCORES.sustained);
    apply(ui.evCombined, ui.evCombinedScore, !!evidence.combined, EVIDENCE_SCORES.combined);
  }

  function renderFaults(faults) {
    clearChildren(ui.faultList);

    if (!faults || faults.length === 0) {
      const item = document.createElement("li");
      item.className = "no-fault";
      item.textContent = "No active faults";
      ui.faultList.appendChild(item);
      return;
    }

    faults.forEach(function (fault) {
      const item = document.createElement("li");
      item.textContent = faultLabels[fault] || formatStateLabel(fault.replace(/_/g, " "));
      ui.faultList.appendChild(item);
    });
  }

  function renderWorkflow(steps, activeStatus, orderedStatuses) {
    const currentIndex = Math.max(0, orderedStatuses.indexOf(activeStatus));

    orderedStatuses.forEach(function (statusName, index) {
      const stepElement = steps[statusName];
      stepElement.classList.remove("is-complete", "is-current");

      if (index < currentIndex) {
        stepElement.classList.add("is-complete");
      } else if (index === currentIndex) {
        stepElement.classList.add("is-current");
      }

      if (activeStatus === orderedStatuses[orderedStatuses.length - 1] && index === currentIndex) {
        stepElement.classList.add("is-complete");
      }
    });
  }

  function updateDispatch(status) {
    const dispatch = status.dispatch || {};
    const hasDispatch = !!dispatch.active;
    ui.dispatchPanel.hidden = !hasDispatch;

    if (!hasDispatch) {
      return;
    }

    ui.dispatchPanel.classList.toggle("is-warning", status.state === "watch");
    ui.dispatchPanel.classList.toggle("is-alert", status.state === "alert");

    setText(ui.dispatchMode, formatStateLabel(dispatch.mode || "simulated") + " Workflow");
    setText(ui.dispatchIncident, dispatch.incidentLabel || "No active incident");
    setText(ui.dispatchZone, dispatch.targetZone || "Unassigned");
    setText(ui.dispatchLastAnomaly, formatRelativeFromUptime(status.uptimeMs, status.lastAnomalyAtMs));

    const teamStatus = dispatch.teamStatus || "pending";
    const droneStatus = dispatch.droneStatus || "pending";

    setText(ui.teamStatusLabel, formatStateLabel(teamStatus));
    setText(ui.droneStatusLabel, formatStateLabel(droneStatus));

    renderWorkflow({
      pending: ui.teamPending,
      requested: ui.teamRequested,
      enroute: ui.teamEnroute,
      onsite: ui.teamOnsite,
    }, teamStatus, TEAM_STEPS);

    renderWorkflow({
      pending: ui.dronePending,
      requested: ui.droneRequested,
      airborne: ui.droneAirborne,
      delivering: ui.droneDelivering,
      complete: ui.droneComplete,
    }, droneStatus, DRONE_STEPS);

    ui.dispatchTeamBtn.disabled = teamStatus !== "pending";
    ui.dispatchDroneBtn.disabled = droneStatus !== "pending";
    setText(ui.dispatchTeamBtn, teamStatus === "pending" ? "Request Rescue Team" : "Rescue Team " + formatStateLabel(teamStatus));
    setText(ui.dispatchDroneBtn, droneStatus === "pending" ? "Request Relief Drone" : "Relief Drone " + formatStateLabel(droneStatus));
  }

  function createEventBadge(event) {
    const badge = document.createElement("span");
    const mapping = eventBadgeMap[event.type] || {
      label: (event.type || "info").slice(0, 5).toUpperCase(),
      className: event.state === "alert" ? "badge-alert" : event.state === "watch" ? "badge-watch" : "badge-normal",
    };
    badge.className = "event-badge " + mapping.className;
    badge.textContent = mapping.label;
    return badge;
  }

  function renderEvents(events) {
    clearChildren(ui.eventLog);

    if (!events || events.length === 0) {
      const item = document.createElement("li");
      item.className = "timeline-item";

      const badge = document.createElement("span");
      badge.className = "event-badge badge-info";
      badge.textContent = "INFO";

      const message = document.createElement("span");
      message.className = "event-message";
      message.textContent = "Waiting for node telemetry...";

      const time = document.createElement("span");
      time.className = "event-time";
      time.textContent = "--";

      item.appendChild(badge);
      item.appendChild(message);
      item.appendChild(time);
      ui.eventLog.appendChild(item);
      return;
    }

    events.forEach(function (event) {
      const item = document.createElement("li");
      item.className = "timeline-item";

      const badge = createEventBadge(event);
      const message = document.createElement("span");
      message.className = "event-message";
      message.textContent = event.message || "--";

      const time = document.createElement("span");
      time.className = "event-time";
      time.textContent = formatRelativeFromUptime(state.currentUptimeMs, event.timestampMs);

      item.appendChild(badge);
      item.appendChild(message);
      item.appendChild(time);
      ui.eventLog.appendChild(item);
    });
  }

  function fillConfig(config) {
    const detection = config.detection || {};
    const sensors = config.sensors || {};

    if (ui.tempWatchC && document.activeElement !== ui.tempWatchC) {
      ui.tempWatchC.value =
        detection.tempWatchC != null ? detection.tempWatchC :
        detection.tempWatchDeltaC != null ? detection.tempWatchDeltaC : "";
    }

    if (ui.tempAlertC && document.activeElement !== ui.tempAlertC) {
      ui.tempAlertC.value =
        detection.tempAlertC != null ? detection.tempAlertC :
        detection.tempAlertDeltaC != null ? detection.tempAlertDeltaC : "";
    }

    if (ui.audioClusterPeaks && document.activeElement !== ui.audioClusterPeaks) {
      ui.audioClusterPeaks.value =
        detection.audioClusterPeaks != null ? detection.audioClusterPeaks :
        sensors.audioMinThreshold != null ? sensors.audioMinThreshold : "";
    }
  }

  function applyDashboard(data) {
    const status = data.status || {};
    const sensors = data.sensors || {};
    const config = data.config || {};
    const events = data.events || [];

    state.currentUptimeMs = status.uptimeMs || 0;
    updateThreat(status, sensors);
    updateNodeStatus(status);
    updateSensors(sensors);
    updateEvidence(status.evidence || {});
    updateDispatch(status);
    renderFaults(status.faults || []);
    renderEvents(events);
    fillConfig(config);
  }

  async function parseResponse(response) {
    const text = await response.text();
    if (!text) {
      return {};
    }

    try {
      return JSON.parse(text);
    } catch (error) {
      return { raw: text, parseError: error };
    }
  }

  async function sendJson(path, body) {
    const response = await window.fetch(path, {
      method: body ? "POST" : "GET",
      headers: body ? { "Content-Type": "application/json" } : undefined,
      body: body ? JSON.stringify(body) : undefined,
      cache: "no-store",
    });
    const payload = await parseResponse(response);

    if (!response.ok) {
      const message = payload && payload.error ? payload.error : "Request failed with HTTP " + response.status + ".";
      throw new Error(message);
    }

    return payload;
  }

  function nextPollDelay() {
    return document.hidden ? HIDDEN_POLL_INTERVAL_MS : POLL_INTERVAL_MS;
  }

  function scheduleRefresh(delayMs) {
    window.clearTimeout(state.timerId);
    state.timerId = window.setTimeout(function () {
      void refreshDashboard();
    }, delayMs);
  }

  async function refreshDashboard() {
    if (state.inFlight) {
      scheduleRefresh(nextPollDelay());
      return;
    }

    state.inFlight = true;
    setBusy(true);

    try {
      const dashboard = await sendJson("/api/dashboard");
      applyDashboard(dashboard);
      state.failureCount = 0;
      setConnectivity(true);
    } catch (error) {
      state.failureCount += 1;
      if (state.failureCount >= 2) {
        setConnectivity(false);
      }
    } finally {
      state.inFlight = false;
      setBusy(false);
      scheduleRefresh(nextPollDelay());
    }
  }

  async function handleAcknowledge() {
    if (ui.ackButton.disabled) {
      return;
    }

    ui.ackButton.disabled = true;
    setText(ui.ackButton, "Acknowledging...");

    try {
      await sendJson("/api/ack", {});
      showToast("Alert acknowledged on the node.", "success");
      await refreshDashboard();
    } catch (error) {
      showToast(error.message, "error");
      await refreshDashboard();
    }
  }

  async function handleManualCheck(event) {
    event.preventDefault();
    const note = ui.note.value.trim();
    if (!note) {
      showToast("Add a short field note before submitting.", "error");
      return;
    }

    try {
      await sendJson("/api/check", { note: note });
      ui.note.value = "";
      showToast("Field note added to the event log.", "success");
      await refreshDashboard();
    } catch (error) {
      showToast(error.message, "error");
    }
  }

  async function handleConfigUpdate(event) {
    event.preventDefault();

    if (!ui.tempWatchC || !ui.tempAlertC || !ui.audioClusterPeaks) {
      showToast("Refresh the dashboard to load the latest control fields.", "error");
      return;
    }

    const watchTemp = Number(ui.tempWatchC.value);
    const alertTemp = Number(ui.tempAlertC.value);
    const audioClusterPeaks = Number(ui.audioClusterPeaks.value);

    if (!Number.isFinite(watchTemp) || !Number.isFinite(alertTemp) || !Number.isFinite(audioClusterPeaks)) {
      showToast("Enter valid numeric threshold values.", "error");
      return;
    }

    if (alertTemp < watchTemp) {
      showToast("Alert temperature must be greater than or equal to watch temperature.", "error");
      return;
    }

    if (audioClusterPeaks < 1) {
      showToast("Sound trigger count must be at least 1.", "error");
      return;
    }

    try {
      await sendJson("/api/config", {
        detection: {
          tempWatchC: watchTemp,
          tempAlertC: alertTemp,
          audioClusterPeaks: audioClusterPeaks,
        },
      });
      showToast("Runtime thresholds updated.", "success");
      await refreshDashboard();
    } catch (error) {
      showToast(error.message, "error");
    }
  }

  async function handleDispatch(path, button, successMessage) {
    if (button.disabled) {
      return;
    }

    button.disabled = true;

    try {
      await sendJson(path, {});
      showToast(successMessage, "success");
      await refreshDashboard();
    } catch (error) {
      showToast(error.message, "error");
      await refreshDashboard();
    }
  }

  function handleVisibilityChange() {
    if (!document.hidden) {
      void refreshDashboard();
      return;
    }

    scheduleRefresh(nextPollDelay());
  }

  function bindEvents() {
    if (ui.themeToggle) {
      ui.themeToggle.addEventListener("click", function () {
        setTheme(ui.body.classList.contains("light-mode") ? "dark" : "light");
      });
    }

    if (ui.ackButton) {
      ui.ackButton.addEventListener("click", function () {
        void handleAcknowledge();
      });
    }

    if (ui.checkForm) {
      ui.checkForm.addEventListener("submit", function (event) {
        void handleManualCheck(event);
      });
    }

    if (ui.configForm) {
      ui.configForm.addEventListener("submit", function (event) {
        void handleConfigUpdate(event);
      });
    }

    if (ui.dispatchTeamBtn) {
      ui.dispatchTeamBtn.addEventListener("click", function () {
        void handleDispatch("/api/dispatch/team", ui.dispatchTeamBtn, "Rescue team request sent.");
      });
    }

    if (ui.dispatchDroneBtn) {
      ui.dispatchDroneBtn.addEventListener("click", function () {
        void handleDispatch("/api/dispatch/drone", ui.dispatchDroneBtn, "Relief drone request sent.");
      });
    }

    document.addEventListener("visibilitychange", handleVisibilityChange);
  }

  loadTheme();
  bindEvents();
  void refreshDashboard();
})();
