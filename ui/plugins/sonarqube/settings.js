// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

// The settings of SonarQube for IDE, kept as this plugin's own, and given to the server as the `sonarlint` section that
// it asks for. A connection's token stays in the system's keychain.

// Every setting, and what it is where the reader sets none.
const DEFAULTS = {
  connectedMode: { connections: { sonarqube: [], sonarcloud: [] }, project: {} },
  automaticAnalysis: true,
  rules: {},
  pathToCompileCommands: null,
  testFilePattern: "",
  analysisExcludesStandalone: "",
  pathToNodeExecutable: null,
  focusOnNewCode: false,
  output: { showVerboseLogs: false },
  analyzerProperties: null,
  ls: { vmargs: null },
};

// `value` filled in from `fallback` where it leaves a member of it out.
function filled(value, fallback) {
  if (fallback === null || typeof fallback !== "object" || Array.isArray(fallback)) {
    return value === undefined ? fallback : value;
  }
  const own = value !== null && typeof value === "object" && !Array.isArray(value) ? value : {};
  const whole = { ...own };
  for (const [name, inner] of Object.entries(fallback)) {
    whole[name] = filled(own[name], inner);
  }
  return whole;
}

// The settings read, the defaults filled in.
async function settingsRead() {
  const retained = await orior.settings.read().catch(() => null);
  sonar.settings = filled(retained ?? {}, DEFAULTS);
  return sonar.settings;
}

// The settings changed by `change`, written, and the server told to ask for them again.
async function settingsChanged(change) {
  const settings = sonar.settings ?? (await settingsRead());
  change(settings);
  await orior.settings.write(settings);
  if (sonar.started) {
    await orior.server.notify("workspace/didChangeConfiguration", { settings: {} });
  }
}

// The `sonarlint` section as the server reads it: the settings, with its usage statistics off. A setting set to nothing
// stays out, as the server takes no null.
function configuration() {
  const settings = sonar.settings ?? filled({}, DEFAULTS);
  const section = {
    connectedMode: settings.connectedMode,
    automaticAnalysis: settings.automaticAnalysis,
    rules: settings.rules,
    pathToCompileCommands: settings.pathToCompileCommands,
    testFilePattern: settings.testFilePattern,
    analysisExcludesStandalone: settings.analysisExcludesStandalone,
    pathToNodeExecutable: settings.pathToNodeExecutable,
    focusOnNewCode: settings.focusOnNewCode,
    output: settings.output,
    analyzerProperties: settings.analyzerProperties ?? {},
    disableTelemetry: true,
  };
  return Object.fromEntries(Object.entries(section).filter(([, value]) => value !== null && value !== undefined));
}

orior.server.on("workspace/configuration", async ({ items }) => {
  await (sonar.settings ? null : settingsRead());
  return (items ?? []).map((item) => {
    sonar.folder ??= item?.scopeUri ?? null;
    const whole = configuration();
    if (!item?.section || item.section === "sonarlint") {
      return whole;
    }
    // a part of the section, as `sonarlint.output` names it
    return item.section
      .replace(/^sonarlint\.?/, "")
      .split(".")
      .reduce((at, name) => at?.[name] ?? null, whole);
  });
});

// The key that the keychain keeps a connection's token by: a server's address, or an organization. Where the
// connection names a region, the region goes before it.
function tokenKey(connection) {
  if (connection.serverUrl !== undefined) {
    return connection.serverUrl;
  }
  const region = connection.region ? connection.region + "_" : "";
  return region + connection.organizationKey;
}

orior.server.on("sonarlint/getTokenForServer", async (serverOrOrganization) =>
  orior.secrets.read(String(serverOrOrganization)),
);

// The JVM's own arguments that the settings give, each as the server starts with it.
function machineArguments() {
  const line = String(sonar.settings?.ls?.vmargs ?? "");
  return (line.match(/(?:[^\s"]+|"[^"]*")+/g) ?? [])
    .map((one) => one.replace(/(\\)?"/g, (whole, slash) => (slash ? whole : "")).replaceAll(String.raw`\"`, '"'))
    .filter((one, at, all) => all.indexOf(one) === at);
}

// The settings that the panel turns on and off, each by its name in the draft, with its label.
const CHOICES = [
  ["automaticAnalysis", "Analyze files as they open and change"],
  ["focusOnNewCode", "Focus on new code"],
  ["verbose", "Verbose logging in the output"],
];

// The draft of the choices, from the settings.
function draftOf(settings) {
  return {
    automaticAnalysis: Boolean(settings.automaticAnalysis),
    focusOnNewCode: Boolean(settings.focusOnNewCode),
    verbose: Boolean(settings.output.showVerboseLogs),
  };
}

// The fields of an object of the settings: a field for each of its keys under `prefix`, its text the value's. The
// text is the value itself where `json` is false, and its JSON where it is true. Then comes an empty field `prefix`
// of the label `label`, for a JSON object of more keys.
function objectFields(prefix, label, object, json, fields) {
  const rows = Object.entries(object ?? {}).map(([key, value]) => {
    const name = `${prefix}:${key}`;
    return field(name, key, fields[name] ?? (json ? JSON.stringify(value) : String(value)), "settings-save");
  });
  return [...rows, field(prefix, label, fields[prefix] ?? "", "settings-save")];
}

// The object that the fields under `prefix` give: each key's text, read as JSON where `json`. A key of empty text
// stays out, and the keys of the JSON object of the field `prefix` go in. A text that is no JSON keeps the key's
// value of `before`.
function objectFromFields(prefix, fields, before, json) {
  const read = (text, fallback) => {
    try {
      return JSON.parse(text);
    } catch {
      return fallback;
    }
  };
  const object = {};
  for (const [name, text] of Object.entries(fields)) {
    if (!name.startsWith(`${prefix}:`) || !String(text).trim()) {
      continue;
    }
    const key = name.slice(prefix.length + 1);
    object[key] = json ? read(text, before?.[key]) : String(text);
  }
  const added = String(fields[prefix] ?? "").trim() ? read(fields[prefix], {}) : {};
  return { ...object, ...(added !== null && typeof added === "object" && !Array.isArray(added) ? added : {}) };
}

// The settings panel: a row for each choice, a field for each text, and Save. The text of `fields` stays in its field
// where the caller gives it.
async function drawSettings(fields = {}) {
  const settings = sonar.settings ?? (await settingsRead());
  sonar.draft ??= draftOf(settings);
  const text = (name, label, value, about) => [
    field(name, label, fields[name] ?? value ?? "", "settings-save"),
    ...prose(about),
  ];
  const choices = CHOICES.map(([name, label]) =>
    item({ name: label, status: sonar.draft[name] ? "On" : "Off", command: "settings-choice", value: name }),
  );
  await displayed("settings", {
    actions: [action("Save", "settings-save"), action("Start the Server Again", "settings-restart")],
    rows: [
      heading("SonarQube settings"),
      ...choices,
      ...text(
        "analysisExcludesStandalone",
        "Files excluded from analysis",
        settings.analysisExcludesStandalone,
        "Globs, separated by commas, of files left out of analysis while the tree is bound to no project.",
      ),
      ...text("testFilePattern", "Test files", settings.testFilePattern, "A glob of the files analysed as tests."),
      ...text(
        "pathToCompileCommands",
        "Compilation database",
        settings.pathToCompileCommands,
        "The path to compile_commands.json for C and C++ analysis.",
      ),
      ...text(
        "pathToNodeExecutable",
        "Node.js",
        settings.pathToNodeExecutable,
        "The Node.js program JavaScript and TypeScript are analysed with; the one on the path where none is named.",
      ),
      ...text(
        "vmargs",
        "Java arguments",
        settings.ls.vmargs,
        "Arguments the language server's Java starts with, as -Xmx1024m; taken as the server starts again.",
      ),
      heading("Analyzer properties"),
      ...objectFields("analyzerProperties", "Analyzer properties", settings.analyzerProperties, false, fields),
      ...prose("A JSON object of properties passed to the analyzers."),
      heading("Rules"),
      ...objectFields("rules", "Rules", settings.rules, true, fields),
      ...prose("Each rule's key and its level, on or off, and its parameters."),
    ],
  });
}

onPressed("settings-choice", async (name, fields) => {
  const settings = sonar.settings ?? (await settingsRead());
  sonar.draft ??= draftOf(settings);
  if (name in sonar.draft) {
    sonar.draft[name] = !sonar.draft[name];
  }
  await drawSettings(fields);
});

onPressed("settings-save", async (value, fields) => {
  await settingsChanged((settings) => {
    const draft = sonar.draft ?? draftOf(settings);
    settings.automaticAnalysis = draft.automaticAnalysis;
    settings.focusOnNewCode = draft.focusOnNewCode;
    settings.output.showVerboseLogs = draft.verbose;
    settings.analysisExcludesStandalone = String(fields.analysisExcludesStandalone ?? "");
    settings.testFilePattern = String(fields.testFilePattern ?? "");
    settings.pathToCompileCommands = String(fields.pathToCompileCommands ?? "") || null;
    settings.pathToNodeExecutable = String(fields.pathToNodeExecutable ?? "") || null;
    settings.ls.vmargs = String(fields.vmargs ?? "") || null;
    const properties = objectFromFields("analyzerProperties", fields, settings.analyzerProperties, false);
    settings.analyzerProperties = Object.keys(properties).length ? properties : null;
    settings.rules = objectFromFields("rules", fields, settings.rules, true);
  });
  sonar.draft = null;
  await drawSettings();
});
