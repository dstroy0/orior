// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

// What the reader asks of the analysis. That is an issue's, a hotspot's or a dependency risk's
// status changed on the server. Also a file analyzed, or the files that git sees changed, and local
// issues reopened. Then the tree scanned for hotspots. Last, the compilation database chosen, and the
// analyzers that the server holds, shown.

// The labels of a dependency risk's transitions, by the transition.
const RISK_TRANSITIONS = { CONFIRM: "Confirm", REOPEN: "Reopen", SAFE: "Safe", ACCEPT: "Accept" };

// The panel that the reader chooses a status in, as `sonar.changing` holds it. It has a row for each allowed status,
// the chosen one lit, a comment where the server asks for one, and Change Status. The comment holds the text of
// `fields`.
async function drawStatus(fields = {}) {
  const changing = sonar.changing;
  if (!changing) {
    return;
  }
  const options = changing.statuses.map((one) =>
    item({
      name: changing.labels[one] ?? one,
      status: one === changing.status ? "(chosen)" : "",
      command: "status-chosen",
      value: one,
    }),
  );
  const comment = changing.comment ? [field("comment", changing.comment, fields.comment ?? "", "status-change")] : [];
  await displayed("status", {
    actions: [action("Change Status", "status-change")],
    rows: [heading(changing.title), ...options, ...comment],
  });
}

// A status change begun: what it changes, the panel's title and the statuses the server allows. Also the comment
// that it asks for, and the labels of the statuses.
async function statusBegun(what, title, statuses, comment, labels = {}) {
  sonar.changing = { ...what, title, statuses, comment, labels, status: null, text: "" };
  await drawStatus();
}

// An issue resolved: the statuses the server allows for it chosen from, and a comment.
async function issueResolving(folder, issueKey, fileUri, isTaintIssue) {
  if (!(await started())) {
    return;
  }
  const allowed = await orior.server
    .request("sonarlint/checkIssueStatusChangePermitted", { folderUri: folder, issueKey })
    .catch(() => null);
  if (!allowed?.permitted) {
    logged(`Status change is not permitted: ${allowed?.notPermittedReason ?? "no answer"}`);
    await told(`Status change is not permitted: ${allowed?.notPermittedReason ?? ""}`);
    return;
  }
  await statusBegun(
    { type: "issue", folder, key: issueKey, fileUri, isTaintIssue: Boolean(isTaintIssue) },
    "Resolve Issue",
    allowed.allowedStatuses,
    "Consider providing a reason for muting the issue (leave empty for not adding a new comment)",
  );
}

// A hotspot's status changed: the statuses the server allows for it chosen from.
async function hotspotChanging(hotspotKey, fileUri) {
  const allowed = await orior.server
    .request("sonarlint/getAllowedHotspotStatuses", { hotspotKey, folderUri: sonar.folder, fileUri })
    .catch(() => null);
  if (!allowed) {
    return;
  }
  if (!allowed.permitted) {
    await told(`Not permitted to change hotspot status. Reason: ${allowed.notPermittedReason}`);
    return;
  }
  if (!allowed.allowedStatuses.length) {
    await told("There are no allowed statuses to set for this hotspot");
    return;
  }
  await statusBegun(
    { type: "hotspot", key: hotspotKey, fileUri },
    "Change hotspot status",
    allowed.allowedStatuses,
    null,
  );
}

// A dependency risk's status changed: the transitions the server allows chosen from, and a reason.
async function riskChanging(folder, riskKey) {
  const answer = await orior.server
    .request("sonarlint/getDependencyRiskTransitions", { dependencyRiskId: riskKey })
    .catch(() => null);
  const transitions = answer?.transitions ?? [];
  if (!transitions.length) {
    await told("Status change is not permitted for this dependency risk.");
    return;
  }
  await statusBegun(
    { type: "risk", folder, key: riskKey },
    "Change Dependency Risk Status",
    transitions,
    "Provide a reason for changing the dependency risk status (required for 'Accept' and 'Safe' transitions)",
    RISK_TRANSITIONS,
  );
}

onPressed("status-chosen", async (status, fields) => {
  if (sonar.changing?.statuses.includes(status)) {
    sonar.changing.status = status;
  }
  await drawStatus(fields);
});

// The change asked of the reader once more: the server holds the status that it sets.
onPressed("status-change", async (value, fields) => {
  const changing = sonar.changing;
  if (!changing?.status) {
    return;
  }
  changing.text = String(fields.comment ?? "");
  const what = { issue: "issue", hotspot: "hotspot", risk: "dependency risk" }[changing.type];
  await confirmed(
    `Are you sure you want to change the status of this ${what}? The status will be changed on the server.`,
    [action("Yes", "status-changed")],
  );
});

onConfirmed("status-changed", async () => {
  const one = sonar.changing;
  sonar.changing = null;
  if (!one?.status) {
    return;
  }
  if (one.type === "issue") {
    await orior.server.notify("sonarlint/changeIssueStatus", {
      configurationScopeId: one.folder,
      issueId: one.key,
      newStatus: one.status,
      fileUri: one.fileUri,
      comment: one.text,
      isTaintIssue: one.isTaintIssue,
    });
  } else if (one.type === "hotspot") {
    await orior.server.notify("sonarlint/changeHotspotStatus", {
      hotspotKey: one.key,
      newStatus: one.status,
      fileUri: one.fileUri,
    });
  } else {
    await orior.server.notify("sonarlint/changeDependencyRiskStatus", {
      configurationScopeId: one.folder,
      dependencyRiskKey: one.key,
      transition: one.status,
      comment: one.text,
    });
  }
  await orior.panels.hide("status");
});

onPressed("finding-resolve", async (value) => {
  const one = listedFinding(value);
  if (one) {
    await issueResolving(sonar.folder, one.finding.data?.serverIssueKey, one.uri, true);
  }
});

onPressed("hotspot-status", async (value) => {
  const one = listedFinding(value);
  if (one) {
    await hotspotChanging(one.finding.data?.serverIssueKey ?? one.finding.data?.entryKey, one.uri);
  }
});

onPressed("risk-status", async (value) => {
  const one = listedFinding(value);
  if (one) {
    await riskChanging(sonar.folder, one.finding.data?.entryKey);
  }
});

// The file the editor shows, with its URI, or null where it shows none.
async function activeFile() {
  const path = await orior.editor.active().catch(() => null);
  return path ? { path, uri: uriInTree(path) } : null;
}

// The file the editor shows analyzed now, the settings' exclusions aside.
async function analysedNow() {
  const file = await activeFile();
  if (!file || !(await started())) {
    return;
  }
  const text = await orior.editor.text(file.path).catch(() => null);
  if (text !== null) {
    await orior.server.notify("sonarlint/analyseOpenFileIgnoringExcludes", {
      triggeredByUser: true,
      textDocument: { uri: file.uri, languageId: "", version: 1, text },
    });
  }
}

// The files git sees changed analyzed.
async function changedAnalysed() {
  if ((await started()) && sonar.folder) {
    await orior.server.notify("sonarlint/analyzeVCSChangedFiles", { configScopeIds: [sonar.folder] });
  }
}

// The issues resolved in the file the editor shows, while no binding holds them, reopened.
async function reopened() {
  const file = await activeFile();
  if (file && (await started())) {
    await orior.server.notify("sonarlint/reopenResolvedLocalIssues", {
      configurationScopeId: sonar.folder,
      relativePath: file.path,
      fileUri: file.uri,
    });
  }
}

// The tree scanned for hotspots, where the server can find them. Its files of the languages that it reads go to it. A
// scan of more than the max files shows its question first, and the question's action scans.
async function hotspotsScanned() {
  if (!(await started()) || !sonar.folder) {
    return;
  }
  const supported = await orior.server
    .request("sonarlint/checkLocalDetectionSupported", { uri: sonar.folder })
    .catch(() => null);
  if (!supported?.isSupported) {
    await told(`The project is not compatible with local hotspot detection: ${supported?.reason ?? ""}`);
    return;
  }
  const patterns =
    (await orior.server.request("sonarlint/listSupportedFilePatterns", { uri: sonar.folder }).catch(() => null))
      ?.patterns ?? [];
  const paths = await scannedFiles(patterns);
  if (paths.length > SCAN_FILES_MAX) {
    sonar.scan = paths;
    await confirmed(
      `There are ${paths.length} files to analyze for hotspots in the tree. This might affect performance.`,
      [action("Analyze", "hotspots-scanned")],
    );
    return;
  }
  await hotspotsSent(paths);
}

// The files of `paths` sent to the server to scan for hotspots, and the findings drawn.
async function hotspotsSent(paths) {
  await orior.server.notify("sonarlint/scanFolderForHotspots", {
    folderUri: sonar.folder,
    documents: await scannedDocuments(paths),
  });
  await drawFindings();
}

onConfirmed("hotspots-scanned", async () => {
  const paths = sonar.scan;
  sonar.scan = [];
  if (paths.length && (await started()) && sonar.folder) {
    await hotspotsSent(paths);
  }
});

// The compilation database chosen: from those of the tree, or none.
async function drawCompile(message) {
  const found = (await orior.tree.files().catch(() => [])).filter(
    (path) => path.split("/").pop() === "compile_commands.json",
  );
  const rows = found.map((path) => item({ name: path, command: "compile-choose", value: path }));
  await displayed("compile", {
    actions: [action("Do Not Ask Again", "compile-quiet")],
    rows: [
      heading("Compilation database", `Now: ${sonar.settings?.pathToCompileCommands ?? "none"}`),
      ...(message ? prose(message) : []),
      ...(rows.length
        ? rows
        : prose("No compile_commands.json is in the tree: generate one with your build to analyze C and C++.")),
    ],
  });
}

orior.server.on("sonarlint/needCompilationDatabase", () =>
  sonar.settings?.quietCompile
    ? null
    : drawCompile(
        "SonarQube for IDE is unable to analyze C and C++ file(s) because there is no configured compilation database.",
      ),
);

onPressed("compile-choose", async (path) => {
  await settingsChanged((settings) => {
    settings.pathToCompileCommands = pathOfUri(uriInTree(path));
  });
  await drawCompile(`Analysis configured. Compilation database path is set to: ${path}`);
});

onPressed("compile-quiet", async () => {
  await settingsChanged((settings) => {
    settings.quietCompile = true;
  });
  await orior.panels.hide("compile");
});

// The analyzers the server holds, each with its language, how it is and where it came from.
async function drawLanguages() {
  if (await started()) {
    const answer = await orior.server
      .request("sonarlint/getPluginStatuses", { configurationScopeId: sonar.folder })
      .catch(() => null);
    sonar.statuses = answer?.pluginStatuses ?? sonar.statuses;
  }
  const rows = sonar.statuses
    .slice()
    .sort((one, other) => String(one.language).localeCompare(String(other.language)))
    .map((one) => {
      const server = one.serverVersion ? " " + one.serverVersion : "";
      const overridden = one.overriddenVersion ? " (" + one.overriddenVersion + ")" : "";
      return item({
        name: one.language,
        status: `${one.pluginName} | ${one.state}`,
        detail: `${one.source}${server} | ${one.actualVersion ?? ""}${overridden}`,
      });
    });
  await displayed("languages", {
    rows: [
      heading("Supported languages and analyzers"),
      ...(rows.length
        ? [heading("Language", "Analyzer | State | Source | Version"), ...rows]
        : prose("The server has not said yet.")),
    ],
  });
}
