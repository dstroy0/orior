// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

// The findings: the server's issues, security hotspots, taint vulnerabilities and dependency risks. The panel lists
// them by file under the chosen filter, the new code's first where the tree focuses on it. Also the locations of an
// issue or hotspot, its flows, laid out on the files that they fall in.

// The name of each type of finding, by the type.
const TYPES = { issue: "Issue", hotspot: "Security Hotspot", taint: "Taint Vulnerability", risk: "Dependency Risk" };

// The filters that the panel shows findings by, by the filter's id.
const FILTERS = {
  all: "All",
  fixable: "Fix Available",
  open: "Open Files",
  high: "High Severity",
  current: "Current File",
};

// The impact severities the protocol numbers, by number.
const IMPACTS = ["Info", "Low", "Medium", "High", "Blocker"];

orior.server.on("textDocument/publishDiagnostics", ({ uri, diagnostics }) => {
  sonar.issues.set(uri, diagnostics ?? []);
  if (!(diagnostics ?? []).length) {
    sonar.issues.delete(uri);
  }
});

orior.server.on("sonarlint/publishSecurityHotspots", ({ uri, diagnostics }) => {
  sonar.hotspots.set(uri, diagnostics ?? []);
});

orior.server.on("sonarlint/publishTaintVulnerabilities", ({ uri, diagnostics }) => {
  sonar.taints.set(uri, diagnostics ?? []);
});

orior.server.on("sonarlint/publishDependencyRisks", ({ uri, diagnostics }) => {
  sonar.risks.set(uri, diagnostics ?? []);
});

// Every finding: its type, its file's URI and the diagnostic the server gave.
function everyFinding() {
  const all = [];
  for (const [type, map] of [
    ["issue", sonar.issues],
    ["hotspot", sonar.hotspots],
    ["taint", sonar.taints],
    ["risk", sonar.risks],
  ]) {
    for (const [uri, diagnostics] of map) {
      for (const finding of diagnostics) {
        all.push({ type, uri, finding });
      }
    }
  }
  return all;
}

// Whether a finding shows under the filter.
async function filtered({ uri, finding }, active) {
  const data = finding.data ?? {};
  if (sonar.filter === "fixable") {
    return Boolean(data.hasQuickFix || data.isAiCodeFixable);
  }
  if (sonar.filter === "open") {
    return openInEditor(uri);
  }
  if (sonar.filter === "high") {
    return data.impactSeverity === 3 || data.impactSeverity === 4;
  }
  if (sonar.filter === "current") {
    return active !== null && (await treePathOf(uri)) === active;
  }
  return true;
}

// The row of a finding: what it says, its type and rule, and its place. A press shows it, and the panel's head then
// holds what the reader can do with it.
async function findingRow({ type, uri, finding }, at) {
  const data = finding.data ?? {};
  const place = finding.range?.start ?? { line: 0, character: 0 };
  const path = (await treePathOf(uri)) ?? pathOfUri(uri);
  const status =
    data.status !== undefined && type === "hotspot"
      ? ` | ${["To review", "Acknowledged", "Fixed", "Safe"][data.status] ?? data.status}`
      : "";
  const impact = data.impactSeverity === undefined ? "" : " | " + (IMPACTS[data.impactSeverity] ?? "");
  return item({
    name: finding.message?.value ?? finding.message,
    status: `${path} Ln ${place.line + 1}, Col ${place.character}`,
    detail: `${TYPES[type]}${impact}${status} (${finding.code ?? "unknown"})`,
    command: "finding-show",
    value: at,
  });
}

// The actions of the finding that the reader chose last, by its type.
function findingActions() {
  const one = listedFinding(sonar.selected);
  if (!one) {
    return [];
  }
  const { type, finding } = one;
  const at = sonar.selected;
  const actions = [action("Show", "finding-show", at)];
  if (type === "issue" || type === "taint") {
    actions.push(action("Actions", "finding-actions", at));
  }
  if (type === "taint") {
    actions.push(action("Resolve", "finding-resolve", at), action("Open on Server", "finding-browse", at));
  }
  if (type === "hotspot") {
    actions.push(action("Change Status", "hotspot-status", at));
    if (finding.source === "Remote_Hotspot" || finding.data?.serverIssueKey) {
      actions.push(action("Review on Server", "hotspot-browse", at));
    }
  }
  if (type === "risk") {
    actions.push(action("Change Status", "risk-status", at));
  }
  return actions;
}

// The findings panel: the filters as its tabs, and the findings of the filter. Where the tree focuses on new code,
// the new code's findings stand apart from the older. The finding that the reader chose heads the rows, and its
// actions the head.
async function drawFindings() {
  const active = await orior.editor.active().catch(() => null);
  const every = everyFinding();
  const passed = await Promise.all(every.map((one) => filtered(one, active)));
  const all = every.filter((one, at) => passed[at]);
  const before = listedFinding(sonar.selected);
  sonar.listed = all;
  sonar.selected = before ? all.findIndex((one) => one.uri === before.uri && sameFinding(one, before)) : -1;
  if (sonar.selected < 0) {
    sonar.selected = null;
  }
  const section = async (title, part) =>
    part.length ? [heading(title), ...(await Promise.all(part.map((one) => findingRow(one, all.indexOf(one)))))] : [];
  let body;
  if (sonar.settings?.focusOnNewCode) {
    body = [
      ...(await section(
        "New code",
        all.filter((one) => one.finding.data?.isOnNewCode),
      )),
      ...(await section(
        "Older code",
        all.filter((one) => !one.finding.data?.isOnNewCode),
      )),
    ];
  } else {
    body = await section(`${all.length} findings`, all);
  }
  const chosen = listedFinding(sonar.selected);
  const head = chosen ? [heading(chosen.finding.message?.value ?? chosen.finding.message, TYPES[chosen.type])] : [];
  await displayed("findings", {
    tabs: Object.entries(FILTERS).map(([id, label]) => action(label, "findings-filter", id, id === sonar.filter)),
    actions: [action("Refresh", "findings-filter", sonar.filter), ...findingActions()],
    rows: [...head, ...(body.length ? body : prose("No findings."))],
  });
}

// Whether two findings are the one finding: the same type, place and message.
function sameFinding(one, other) {
  return (
    one.type === other.type &&
    JSON.stringify(one.finding.range) === JSON.stringify(other.finding.range) &&
    JSON.stringify(one.finding.message) === JSON.stringify(other.finding.message)
  );
}

onPressed("findings-filter", async (value) => {
  sonar.filter = FILTERS[value] ? value : "all";
  await drawFindings();
});

// A finding listed in the panel, by the number that lists it.
function listedFinding(value) {
  return value === null || value === undefined ? null : (sonar.listed[Number(value)] ?? null);
}

// A command of the server's run, its failure logged.
async function serverCommand(command, ...args) {
  await orior.server
    .request("workspace/executeCommand", { command, arguments: args })
    .catch((error) => logged(`${command}: ${error.message}`));
}

// A finding shown: its file opened at it, and what the server tells of it, its flows and its rule. The finding becomes
// the reader's choice, and its actions go to the panel's head.
onPressed("finding-show", async (value) => {
  const one = listedFinding(value);
  if (!one) {
    return;
  }
  const { type, uri, finding } = one;
  const data = finding.data ?? {};
  const place = finding.range?.start ?? { line: 0, character: 0 };
  const path = await treePathOf(uri);
  if (sonar.selected !== Number(value)) {
    sonar.selected = Number(value);
    await drawFindings();
  }
  if (path !== null && type !== "risk") {
    await orior.open(path, place.line, place.character);
  }
  if (type === "hotspot") {
    await orior.server
      .request("sonarlint/showHotspotLocations", { hotspotKey: data.entryKey, fileUri: uri })
      .catch(() => {});
    if (finding.source === "Remote_Hotspot" || data.serverIssueKey) {
      const details = await orior.server
        .request("sonarlint/getHotspotDetails", { hotspotId: data.entryKey, fileUri: uri })
        .catch(() => null);
      if (details) {
        await ruleShown({ ...details, isHotspot: true });
      }
    } else {
      await orior.server.notify("sonarlint/showHotspotRuleDescription", { hotspotId: data.entryKey, fileUri: uri });
    }
  } else if (type === "taint") {
    await serverCommand("SonarLint.ShowTaintVulnerabilityFlows", data.serverIssueKey, connectionOfTree());
    await serverCommand("SonarLint.ShowIssueDetailsCodeAction", data.entryKey, uri);
  } else if (type === "issue") {
    await serverCommand("SonarLint.ShowIssueFlows", data.entryKey, uri);
    await serverCommand("SonarLint.ShowIssueDetailsCodeAction", data.entryKey, uri);
  } else {
    await orior.server.notify("sonarlint/openDependencyRiskInBrowser", { folderUri: uri, issueId: data.entryKey });
  }
});

// A finding's actions: its file opened at it, where the editor's quick fixes list what SonarQube offers.
onPressed("finding-actions", async (value) => {
  const one = listedFinding(value);
  const path = one ? await treePathOf(one.uri) : null;
  if (path !== null) {
    const place = one.finding.range?.start ?? { line: 0, character: 0 };
    await orior.open(path, place.line, place.character);
    await told(`${path} is open at the finding: Quick Fix there lists what SonarQube offers for it.`);
  }
});

onPressed("finding-browse", async (value) => {
  const one = listedFinding(value);
  if (one) {
    await serverCommand("SonarLint.BrowseTaintVulnerability", one.finding.data?.serverIssueKey, one.uri);
  }
});

onPressed("hotspot-browse", async (value) => {
  const one = listedFinding(value);
  if (one) {
    await orior.server.notify("sonarlint/openHotspotInBrowser", {
      hotspotId: one.finding.data?.entryKey,
      fileUri: one.uri,
    });
  }
});

// The connection the tree is bound through, null where it is bound to none.
function connectionOfTree() {
  return sonar.settings?.connectedMode?.project?.connectionId ?? null;
}

// The path in the tree of a location, or null where it is outside the tree.
function locationPath(location) {
  return location.uri ? treePathOf(location.uri) : orior.tree.relative(location.filePath).catch(() => null);
}

// The places of an issue or hotspot: the file and line of each location, by flow, a press on each opening it. Also
// marks laid out on the lines that they fall on. A location whose file is absent fails, and a location whose code
// changed says so.
async function drawLocations(issue) {
  sonar.located = issue;
  const flows = issue.flows ?? [];
  const marks = new Map();
  const place = (location, label, path) => {
    const line = Math.max(0, (location.textRange?.startLine ?? 1) - 1);
    if (path !== null) {
      const list = marks.get(path) ?? [];
      list.push({ line, text: (label + " " + (location.message ?? "")).trim() });
      marks.set(path, list);
    }
    const where = path === null ? location.filePath : `${path}:${line + 1}`;
    let note = location.codeMatches === false ? "(code changed)" : "";
    if (location.exists === false) {
      note = "(file missing)";
    }
    return item({
      name: `${label} ${where}`.trim(),
      status: note,
      detail: location.message ?? "",
      failed: location.exists === false,
      command: path === null ? "" : "location-open",
      value: path === null ? null : { path, line, column: location.textRange?.startLineOffset ?? 0 },
    });
  };
  const first = {
    uri: issue.fileUri,
    textRange: issue.textRange,
    message: issue.message,
    exists: true,
    codeMatches: issue.codeMatches,
  };
  // Each flow lists its locations from the last to the first.
  const ordered = flows.map((flow) => (flow.locations ?? []).slice().reverse());
  // The paths of every location, read together, then the list built in order.
  const paths = await Promise.all([first, ...ordered.flat()].map(locationPath));
  const main = place(first, "", paths[0]);
  let next = 1;
  const sections = ordered.flatMap((locations, at) => {
    const prefix = flows.length > 1 ? at + 1 + "." : "";
    const items = locations.map((location, inner) => {
      const row = place(location, prefix + (inner + 1), paths[next]);
      next += 1;
      return row;
    });
    return [heading(flows.length > 1 ? "Flow " + (at + 1) : "Locations"), ...items];
  });
  await Promise.all([...marks].map(([path, list]) => orior.marks.set(path, list)));
  sonar.markedPaths = [...marks.keys()];
  const created = issue.creationDate ? " | " + issue.creationDate : "";
  await displayed("locations", {
    actions: [action("Clear", "locations-clear")],
    rows: [heading(issue.message, `${issue.ruleKey}${created}`), main, ...sections],
  });
  if (issue.shouldOpenRuleDescription) {
    await serverCommand("SonarLint.OpenStandaloneRuleDesc", issue.ruleKey);
  }
}

orior.server.on("sonarlint/showIssueOrHotspot", (issue) => drawLocations(issue));

orior.server.on("sonarlint/showIssue", async (issue) => {
  const path = await treePathOf(issue.fileUri);
  if (path !== null) {
    await orior.open(path, Math.max(0, (issue.textRange?.startLine ?? 1) - 1), issue.textRange?.startLineOffset ?? 0);
  }
  await drawLocations(issue);
});

// A hotspot that the server opens: its file opened at it, and its rule's risk, its exposure and its fix in the rule's
// panel.
orior.server.on("sonarlint/showHotspot", async (hotspot) => {
  const path = await orior.tree.relative(hotspot.ideFilePath).catch(() => null);
  const line = Math.max(0, (hotspot.textRange?.startLine ?? 1) - 1);
  if (path !== null) {
    await orior.open(path, line, hotspot.textRange?.startLineOffset ?? 0);
  }
  const rule = hotspot.rule ?? {};
  const probability = ["High", "Medium", "Low"][rule.vulnerabilityProbability] ?? rule.vulnerabilityProbability;
  sonar.rule = null;
  await displayed("rule", {
    rows: [
      heading(rule.name, rule.key),
      ...prose(hotspot.message),
      heading("", `${rule.securityCategory} | ${probability} probability | ${hotspot.status} | ${hotspot.author}`),
      heading("What's the risk?"),
      ...htmlRows(rule.riskDescription),
      heading("Are you at risk?"),
      ...htmlRows(rule.vulnerabilityDescription),
      heading("How can you fix it?"),
      ...htmlRows(rule.fixRecommendations),
    ],
  });
});

onPressed("location-open", async (value) => {
  if (value?.path) {
    await orior.open(String(value.path), Number(value.line) || 0, Number(value.column) || 0);
  }
});

// The locations displayed cleared, and their marks taken off.
async function locationsCleared() {
  await Promise.all((sonar.markedPaths ?? []).map((path) => orior.marks.set(path, [])));
  sonar.markedPaths = [];
  sonar.located = null;
  await orior.panels.hide("locations");
}

onPressed("locations-clear", () => locationsCleared());
