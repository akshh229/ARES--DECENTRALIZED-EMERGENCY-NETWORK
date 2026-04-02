(function () {
  "use strict";

  const POLL_INTERVAL_MS = 1000;
  const HIDDEN_POLL_INTERVAL_MS = 3000;
  const TOAST_DURATION_MS = 3200;
  const EVIDENCE_SCORES = {
    thermalWeak: 30,
    thermalStrong: 50,
    audioCluster: 25,
    sustained: 15,
    combined: 15,
  };
  const TEAM_STEPS = ["pending", "requested", "enroute", "onsite"];
  const DRONE_STEPS = ["pending", "requested", "airborne", "delivering", "complete"];

  const faultLabels = {
    thermal_sensor_missing: "Thermal sensor is not detected on the I2C bus.",
    thermal_read_failed: "Thermal sampling failed or returned an invalid value.",
    audio_calibrating: "Audio sensor is still calibrating its baseline.",
    filesystem_mount_failed: "LittleFS failed to mount. Dashboard assets may be unavailable.",
  };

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
    main: document.getElementById("mainContent"),
    statusAnnouncer: document.getElementById("statusAnnouncer"),
    actionFeedback: document.getElementById("actionFeedback"),
    connLostOverlay: document.getElementById("connLostOverlay"),
    connDot: document.getElementById("connDot"),
    connLabel: document.getElementById("connLabel"),
    themeToggle: document.getElementById("themeToggle"),
    themeIconMoon: document.getElementById("themeIconMoon"),
    themeIconSun: document.getElementById("themeIconSun"),

    threatState: document.getElementById("threatState"),
    threatSummary: document.getElementById("threatSummary"),
    confidence: document.getElementById("confidence"),
    nodeId: document.getElementById("nodeId"),
    uptime: document.getElementById("uptime"),
    clients: document.getElementById("clients"),

    dispatchPanel: document.getElementById("dispatchPanel"),
    dispatchMode: document.getElementById("dispatchMode"),
    dispatchIncident: document.getElementById("dispatchIncident"),
    dispatchZone: document.getElementById("dispatchZone"),
    dispatchLastAnomaly: document.getElementById("dispatchLastAnomaly"),
    teamStatusLabel: document.getElementById("teamStatusLabel"),
    droneStatusLabel: document.getElementById("droneStatusLabel"),
    dispatchTeamBtn: document.getElementById("dispatchTeamBtn"),
    dispatchDroneBtn: document.getElementById("dispatchDroneBtn"),
    teamPending: document.getElementById("teamPending"),
    teamRequested: document.getElementById("teamRequested"),
    teamEnroute: document.getElementById("teamEnroute"),
    teamOnsite: document.getElementById("teamOnsite"),
    dronePending: document.getElementById("dronePending"),
    droneRequested: document.getElementById("droneRequested"),
    droneAirborne: document.getElementById("droneAirborne"),
    droneDelivering: document.getElementById("droneDelivering"),
    droneComplete: document.getElementById("droneComplete"),

    ambient: document.getElementById("ambient"),
    object: document.getElementById("object"),
    delta: document.getElementById("delta"),
    audioRaw: document.getElementById("audioRaw"),
    audioBaseline: document.getElementById("audioBaseline"),
    audioThreshold: document.getElementById("audioThreshold"),
    audioPeaks: document.getElementById("audioPeaks"),

    ssid: document.getElementById("ssid"),
    ip: document.getElementById("ip"),
    acked: document.getElementById("acked"),

    evThermalWeak: document.getElementById("evThermalWeak"),
    evThermalWeakScore: document.getElementById("evThermalWeakScore"),
    evThermalStrong: document.getElementById("evThermalStrong"),
    evThermalStrongScore: document.getElementById("evThermalStrongScore"),
    evAudioCluster: document.getElementById("evAudioCluster"),
    evAudioClusterScore: document.getElementById("evAudioClusterScore"),
    evSustained: document.getElementById("evSustained"),
    evSustainedScore: document.getElementById("evSustainedScore"),
    evCombined: document.getElementById("evCombined"),
    evCombinedScore: document.getElementById("evCombinedScore"),

    faultList: document.getElementById("faultList"),
    ackButton: document.getElementById("ackButton"),
    checkForm: document.getElementById("checkForm"),
    note: document.getElementById("note"),
    configForm: document.getElementById("configForm"),
    tempWatchDeltaC: document.getElementById("tempWatchDeltaC"),
    tempAlertDeltaC: document.getElementById("tempAlertDeltaC"),
    audioMinThreshold: document.getElementById("audioMinThreshold"),
    eventLog: document.getElementById("eventLog"),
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
      activeSignals.push("strong thermal rise");
    } else if (evidence.thermalWeak) {
      activeSignals.push("moderate thermal rise");
    }

    if (evidence.audioCluster) {
      activeSignals.push("repeated acoustic peaks");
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

    if (!sensors.audioCalibrated) {
      return "Audio baseline is still calibrating. Thermal monitoring remains active.";
    }

    if (!sensors.thermalValid) {
      return "Thermal data is unavailable. Audio monitoring remains active.";
    }

    return "Monitoring local thermal and acoustic evidence from the current field node.";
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
    if (document.activeElement !== ui.tempWatchDeltaC) {
      ui.tempWatchDeltaC.value = config.detection.tempWatchDeltaC;
    }

    if (document.activeElement !== ui.tempAlertDeltaC) {
      ui.tempAlertDeltaC.value = config.detection.tempAlertDeltaC;
    }

    if (document.activeElement !== ui.audioMinThreshold) {
      ui.audioMinThreshold.value = config.sensors.audioMinThreshold;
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

    const watchDelta = Number(ui.tempWatchDeltaC.value);
    const alertDelta = Number(ui.tempAlertDeltaC.value);
    const audioThreshold = Number(ui.audioMinThreshold.value);

    if (!Number.isFinite(watchDelta) || !Number.isFinite(alertDelta) || !Number.isFinite(audioThreshold)) {
      showToast("Enter valid numeric threshold values.", "error");
      return;
    }

    if (alertDelta < watchDelta) {
      showToast("Alert delta must be greater than or equal to watch delta.", "error");
      return;
    }

    try {
      await sendJson("/api/config", {
        sensors: { audioMinThreshold: audioThreshold },
        detection: {
          tempWatchDeltaC: watchDelta,
          tempAlertDeltaC: alertDelta,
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
    ui.themeToggle.addEventListener("click", function () {
      setTheme(ui.body.classList.contains("light-mode") ? "dark" : "light");
    });
    ui.ackButton.addEventListener("click", function () {
      void handleAcknowledge();
    });
    ui.checkForm.addEventListener("submit", function (event) {
      void handleManualCheck(event);
    });
    ui.configForm.addEventListener("submit", function (event) {
      void handleConfigUpdate(event);
    });
    ui.dispatchTeamBtn.addEventListener("click", function () {
      void handleDispatch("/api/dispatch/team", ui.dispatchTeamBtn, "Rescue team request sent.");
    });
    ui.dispatchDroneBtn.addEventListener("click", function () {
      void handleDispatch("/api/dispatch/drone", ui.dispatchDroneBtn, "Relief drone request sent.");
    });
    document.addEventListener("visibilitychange", handleVisibilityChange);
  }

  loadTheme();
  bindEvents();
  void refreshDashboard();
})();
