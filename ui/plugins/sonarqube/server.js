// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

// The language server, started as the first file opens, with the options that SonarQube for IDE
// starts it with. Also what it says of itself: its log, its work in progress, the pages that it
// opens, and its questions to the reader.

// The platform that the server gets told of, from the agent of the page.
function platformName() {
  const agent = globalThis.navigator?.userAgent ?? "";
  if (agent.includes("Windows")) {
    return "win32";
  }
  return agent.includes("Mac") ? "darwin" : "linux";
}

// The options that the server starts with: who asks, and the folder of the analyzers that run
// JavaScript and TypeScript. Also the connections and the rules as the settings hold them, and no
// usage statistics.
function initializationOptions() {
  const settings = sonar.settings;
  return {
    productKey: "orior",
    productName: "orior",
    productVersion: "6.1.1",
    workspaceName: "",
    firstSecretDetected: false,
    showVerboseLogs: settings.output.showVerboseLogs,
    platform: platformName(),
    architecture: "x64",
    additionalAttributes: {},
    enableNotebooks: true,
    clientNodePath: settings.pathToNodeExecutable,
    eslintBridgeServerPath: "{folder}/../../../eslint-bridge",
    connections: settings.connectedMode.connections,
    rules: settings.rules,
    focusOnNewCode: settings.focusOnNewCode,
    automaticAnalysis: settings.automaticAnalysis,
  };
}

// The server started, once, with the settings read first.
async function started() {
  if (sonar.started) {
    return true;
  }
  sonar.starting ??= (async () => {
    await settingsRead();
    try {
      await orior.server.start(initializationOptions(), machineArguments());
      sonar.started = true;
      logged("SonarQube for IDE started");
    } catch (error) {
      logged(`SonarQube for IDE did not start: ${error.message}`);
      await told(error.message, true);
    } finally {
      sonar.starting = null;
    }
    return sonar.started;
  })();
  return sonar.starting;
}

// The server stopped and started again, to take the Java arguments the settings give.
async function restarted() {
  await orior.server.stop().catch(() => {});
  sonar.started = false;
  return started();
}

orior.on("open", ({ path }) => {
  if (path) {
    void started();
  }
});

// The types of message the protocol numbers, by number.
const MESSAGE_TYPES = { 1: "Error", 2: "Warning", 3: "Info", 4: "Log", 5: "Debug" };

orior.server.on("window/logMessage", ({ type, message }) => logged(`${MESSAGE_TYPES[type] ?? "Log"}: ${message}`));

// A message that the server shows goes to the log, and an error opens the panel as well. The server
// tells of its connections and its status as it starts. That text is the log's to hold, not the
// reader's to dismiss.
orior.server.on("window/showMessage", async ({ type, message }) => {
  logged(`${MESSAGE_TYPES[type] ?? "Info"}: ${message}`);
  if (type === 1) {
    await told(message, true);
  }
});

// A message that asks the reader to choose an action. The window has one worker for the server's messages, and so the
// plugin answers at once: it shows the message and chooses no action.
orior.server.on("window/showMessageRequest", async ({ message }) => {
  logged(`Info: ${message}`);
  await told(message);
  return null;
});

orior.server.on("window/workDoneProgress/create", () => null);

orior.server.on("sonarlint/startProgressNotification", async ({ taskId, message }) => {
  sonar.progress.set(taskId, message);
  await orior.chrome.set({ badge: `SonarQube: ${message}` });
});

orior.server.on("sonarlint/endProgressNotification", async ({ taskId }) => {
  sonar.progress.delete(taskId);
  const left = [...sonar.progress.values()].pop();
  await orior.chrome.set({ badge: left ? `SonarQube: ${left}` : "" });
});

orior.server.on("sonarlint/browseTo", (address) => orior.browse(String(address)));

orior.server.on("sonarlint/showSonarLintOutput", () => drawOutput());

orior.server.on("sonarlint/openJavaHomeSettings", () =>
  told(
    "SonarQube for IDE runs on the Java its toolchain carries: File, Toolchains, SonarQube for IDE, names the folder it is found in.",
  ),
);

orior.server.on("sonarlint/openPathToNodeSettings", () => drawSettings());

orior.server.on("sonarlint/canShowMissingRequirementsNotification", () =>
  sonar.settings?.quietRequirements ? "never_again" : "full",
);

orior.server.on("sonarlint/doNotShowMissingRequirementsMessageAgain", () =>
  settingsChanged((settings) => {
    settings.quietRequirements = true;
  }),
);

orior.server.on("sonarlint/showNotificationForFirstSecretsIssue", () =>
  told(
    "SonarQube for IDE detected some secrets in one of the open files. We strongly advise you to review those secrets and ensure they are not committed into repositories.",
  ),
);

orior.server.on("sonarlint/showSoonUnsupportedVersionMessage", async ({ doNotShowAgainId, text }) => {
  const quiet = sonar.settings?.quietVersions ?? [];
  if (!quiet.includes(doNotShowAgainId)) {
    await confirmed(text, [action("Don't Show Again", "version-quiet", String(doNotShowAgainId))]);
  }
});

onConfirmed("version-quiet", (id) =>
  settingsChanged((settings) => {
    settings.quietVersions = [...(settings.quietVersions ?? []), id];
  }),
);

// A certificate that the server does not trust. The answer goes at once: true where the reader trusted the
// certificate before, by its SHA-256 fingerprint, and false where not. A false answer shows the certificate, and Trust
// keeps its fingerprint for the next connection.
orior.server.on("sonarlint/askSslCertificateConfirmation", async (certificate) => {
  await (sonar.settings ? null : settingsRead());
  const fingerprint = String(certificate.sha256Fingerprint ?? "");
  if (fingerprint && (sonar.settings.trustedCertificates ?? []).includes(fingerprint)) {
    return true;
  }
  sonar.certificate = fingerprint;
  const rows = [
    ["Issued to", certificate.issuedTo],
    ["Issued by", certificate.issuedBy],
    ["Valid from", certificate.validFrom],
    ["Valid to", certificate.validTo],
    ["SHA-1", certificate.sha1Fingerprint],
    ["SHA-256", certificate.sha256Fingerprint],
    ["Truststore", certificate.truststorePath],
  ].map(([name, value]) => heading(name, value));
  await displayed("ask", {
    rows: [...prose("SonarQube for IDE found an untrusted server certificate."), ...rows, ...prose("Trust it?")],
    actions: fingerprint ? [action("Trust", "certificate-trust"), action("Don't trust", "ask-dismiss")] : [],
  });
  return false;
});

onConfirmed("certificate-trust", async () => {
  const fingerprint = sonar.certificate;
  sonar.certificate = null;
  if (fingerprint) {
    await settingsChanged((settings) => {
      settings.trustedCertificates = [...(settings.trustedCertificates ?? []), fingerprint];
    });
  }
});

orior.server.on("sonarlint/getJavaConfig", () => null);

orior.server.on("sonarlint/hasJoinedIdeLabs", () => false);

orior.server.on("sonarlint/didChangePluginStatuses", ({ pluginStatuses }) => {
  sonar.statuses = pluginStatuses ?? [];
});

// The rows of a line of the log. Its time is the name of its first row, and its text follows in lines of prose.
function logRows(text) {
  const parts = /^(\[[^\]]*\]) ([\s\S]*)$/.exec(text);
  const lines = wrapped(parts ? parts[2] : text);
  return lines.map((one, at) => heading(at === 0 && parts ? parts[1] : "", one));
}

// The output: the server's log, its lines last first.
async function drawOutput() {
  const lines = sonar.log.slice(-1000).reverse();
  await displayed("output", {
    actions: [action("Refresh", "output-refresh"), action("Clear", "output-clear")],
    rows: [heading("SonarQube output"), ...lines.flatMap(logRows)],
  });
}

onPressed("output-refresh", () => drawOutput());

onPressed("output-clear", async () => {
  sonar.log.length = 0;
  await drawOutput();
});
