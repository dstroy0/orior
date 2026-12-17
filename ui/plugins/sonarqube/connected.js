// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

// The connections to SonarQube Server and SonarQube Cloud. The settings keep each, the keychain keeps its token, and
// the server checks it as the reader saves it. Also the connections that the server asks for as SonarQube opens an
// issue in the editor.

// The regions of SonarQube Cloud.
const REGIONS = ["EU", "US"];

// Every connection, each with whether it is a server's: `cloud` false for SonarQube Server.
function connections() {
  const retained = sonar.settings?.connectedMode?.connections ?? { sonarqube: [], sonarcloud: [] };
  return [
    ...(retained.sonarqube ?? []).map((one) => ({ ...one, cloud: false })),
    ...(retained.sonarcloud ?? []).map((one) => ({ ...one, cloud: true })),
  ];
}

// A connection by its id, null where none has it.
function connectionOf(id) {
  return connections().find((one) => one.connectionId === id) ?? null;
}

// What names a connection: its id, its address or its organization.
function connectionName(one) {
  return one.connectionId || (one.cloud ? one.organizationKey : one.serverUrl);
}

// The address with each slash at its end removed.
function withoutTrailingSlashes(text) {
  let end = text.length;
  while (end > 0 && text[end - 1] === "/") {
    end -= 1;
  }
  return text.slice(0, end);
}

// The address of SonarQube Cloud in the region.
function cloudBase(region) {
  return region === "US" ? "https://sonarqube.us" : "https://sonarcloud.io";
}

// How a connection last checked, as the panel shows it, and whether the check failed.
function checkState(check) {
  if (!check) {
    return { state: "Not checked", failed: false };
  }
  return check.success
    ? { state: "Connected", failed: false }
    : { state: check.reason ?? "Not connected", failed: true };
}

// The panel of every connection, how each last checked, and the binding of the tree. A press on a connection chooses
// it, and the panel's head then holds what the reader can do with it.
async function drawConnections() {
  await settingsRead();
  const all = connections();
  if (!all.some((one) => one.connectionId === sonar.connection)) {
    sonar.connection = null;
  }
  const rows = all.map((one) => {
    const { state, failed } = checkState(sonar.checks.get(one.connectionId));
    const where = one.cloud
      ? `SonarQube Cloud ${one.region ?? "EU"}: ${one.organizationKey}`
      : `SonarQube Server: ${one.serverUrl}`;
    return item({
      name: connectionName(one),
      status: state,
      detail: where,
      failed,
      command: "connection-chosen",
      value: one.connectionId,
    });
  });
  const chosen = sonar.connection;
  const connectionActions = chosen
    ? [
        action("Edit", "connection-edit", chosen),
        action("Check", "connection-check", chosen),
        action("Remove", "connection-remove", chosen),
      ]
    : [];
  const project = sonar.settings.connectedMode.project ?? {};
  const binding = project.projectKey
    ? prose(`The tree is bound to ${project.projectKey} through ${project.connectionId}.`)
    : prose("The tree is bound to no project.");
  const bindingActions = project.projectKey
    ? [
        action("Edit Binding", "binding-edit"),
        action("Remove Binding", "binding-remove"),
        action("Share Configuration", "binding-share"),
      ]
    : [action("Add Binding", "binding-edit"), action("Bind Automatically", "binding-auto")];
  const newCode = [...sonar.newCode.values()][0];
  const definition = newCode
    ? [
        heading("New code"),
        ...prose(`${newCode.newCodeDefinitionOrMessage}${newCode.isSupported ? "" : " (not supported)"}`),
      ]
    : [];
  await displayed("connections", {
    actions: [
      action("Connect to SonarQube Server", "connection-new", "server"),
      action("Connect to SonarQube Cloud", "connection-new", "cloud"),
      ...connectionActions,
      ...bindingActions,
    ],
    rows: [
      heading("Connections"),
      ...(rows.length ? rows : prose("No connections.")),
      heading("Binding"),
      ...binding,
      ...definition,
    ],
  });
}

onPressed("connection-chosen", async (id) => {
  sonar.connection = sonar.connection === id ? null : id;
  await drawConnections();
});

// The form that makes or edits a connection, as it starts: SonarQube Cloud where `cloud`, the connection `id` it edits,
// its region and whether it notifies. The fields start from the connection, or from `values` where the caller gives
// them.
async function connectionFormed(cloud, id, values) {
  const one = id ? connectionOf(id) : null;
  sonar.form = {
    cloud,
    previous: id ?? null,
    region: one?.region ?? "EU",
    notifications: !one?.disableNotifications,
  };
  const token = one ? ((await orior.secrets.read(tokenKey(one)).catch(() => null)) ?? "") : "";
  const fields = {
    serverUrl: one?.serverUrl ?? "http://localhost:9000",
    organizationKey: one?.organizationKey ?? "",
    token,
    connectionId: one?.connectionId ?? "",
    ...values,
  };
  await drawConnection(null, fields);
}

// The form of `sonar.form` drawn: a server's address, or a cloud organization and its region. Also its token, its
// name, and whether it notifies. The fields hold the text of `fields`, and `message` tells what failed.
async function drawConnection(message, fields) {
  const form = sonar.form ?? { cloud: false, previous: null, region: "EU", notifications: true };
  const product = form.cloud ? "SonarQube Cloud" : "SonarQube Server";
  const where = form.cloud
    ? [
        field("organizationKey", "Organization key", fields.organizationKey ?? "", "connection-save"),
        heading("Region"),
        ...REGIONS.map((region) =>
          item({
            name: region,
            status: region === form.region ? "(displayed)" : "",
            command: "connection-region",
            value: region,
          }),
        ),
      ]
    : [field("serverUrl", "Server URL", fields.serverUrl ?? "", "connection-save")];
  await displayed("connection", {
    actions: [
      action("Save Connection", "connection-save"),
      action("Generate Token", "connection-token"),
      ...(form.cloud ? [action("List My Organizations", "connection-organizations")] : []),
    ],
    rows: [
      heading(`${form.previous ? "Edit" : "New"} ${product} connection`),
      ...(message ? failure(message) : []),
      ...where,
      field("token", "Token", fields.token ?? "", "connection-save", true),
      field("connectionId", "Connection name", fields.connectionId ?? "", "connection-save"),
      item({
        name: `Receive notifications from ${product}`,
        status: form.notifications ? "On" : "Off",
        command: "connection-notifications",
      }),
    ],
  });
}

onPressed("connection-region", async (region, fields) => {
  if (sonar.form && REGIONS.includes(region)) {
    sonar.form.region = region;
  }
  await drawConnection(null, fields);
});

onPressed("connection-notifications", async (value, fields) => {
  if (sonar.form) {
    sonar.form.notifications = !sonar.form.notifications;
  }
  await drawConnection(null, fields);
});

// The connection that the form holds, as the settings retain it.
function connectionFromFields(fields) {
  const form = sonar.form ?? { cloud: false, region: "EU", notifications: true };
  const base = { connectionId: String(fields.connectionId ?? "").trim(), disableNotifications: !form.notifications };
  if (form.cloud) {
    const organizationKey = String(fields.organizationKey ?? "").trim();
    return {
      ...base,
      connectionId: base.connectionId || organizationKey,
      organizationKey,
      region: REGIONS.includes(form.region) ? form.region : "EU",
    };
  }
  const serverUrl = withoutTrailingSlashes(String(fields.serverUrl ?? "").trim());
  return { ...base, connectionId: base.connectionId || serverUrl, serverUrl };
}

// A connection saved. The server checks it with its token first. The settings keep it, the keychain keeps its token,
// and the server gets notice of a changed token.
async function connectionSaved(one, token, previous) {
  if (!(await started())) {
    return "The server did not start";
  }
  const cloud = one.organizationKey !== undefined;
  const params = cloud
    ? { token, organization: one.organizationKey, region: one.region }
    : { token, serverUrl: one.serverUrl };
  const check = await orior.server
    .request("sonarlint/checkConnection", params)
    .catch((error) => ({ success: false, reason: error.message }));
  if (!check?.success) {
    return check?.reason ?? "The connection could not be checked";
  }
  await orior.secrets.write(tokenKey(one), token);
  await settingsChanged((settings) => {
    const retained = settings.connectedMode.connections;
    retained.sonarqube = (retained.sonarqube ?? []).filter(
      (other) => other.connectionId !== previous && other.connectionId !== one.connectionId,
    );
    retained.sonarcloud = (retained.sonarcloud ?? []).filter(
      (other) => other.connectionId !== previous && other.connectionId !== one.connectionId,
    );
    (cloud ? retained.sonarcloud : retained.sonarqube).push(one);
  });
  await orior.server.notify("sonarlint/onTokenUpdate", { connectionId: one.connectionId, token });
  sonar.checks.set(one.connectionId, { connectionId: one.connectionId, success: true });
  return null;
}

onPressed("connection-new", (value) => connectionFormed(value === "cloud", null));

onPressed("connection-edit", (id) => {
  const one = connectionOf(id);
  return one ? connectionFormed(one.cloud, id) : drawConnections();
});

onPressed("connection-save", async (value, fields) => {
  const one = connectionFromFields(fields);
  const token = String(fields.token ?? "");
  if (!(one.serverUrl || one.organizationKey) || !token) {
    await drawConnection("A connection needs its address or organization, and a token", fields);
    return;
  }
  const failed = await connectionSaved(one, token, sonar.form?.previous ?? null);
  if (failed) {
    await drawConnection(failed, fields);
    return;
  }
  sonar.form = null;
  await orior.panels.hide("connection");
  // a connection the shared configuration suggested binds the tree to the project it names
  const suggested = sonar.suggested;
  if (suggested && (suggested.serverUrl === one.serverUrl || suggested.organization === one.organizationKey)) {
    sonar.suggested = null;
    await boundTo(one.connectionId, suggested.projectKey);
    return;
  }
  await drawConnections();
});

onPressed("connection-token", async (value, fields) => {
  if (!(await started())) {
    return;
  }
  const form = sonar.form ?? { cloud: false, region: "EU" };
  const base = form.cloud ? cloudBase(form.region) : withoutTrailingSlashes(String(fields.serverUrl ?? "").trim());
  const answer = await orior.server.request("sonarlint/generateToken", { baseServerUrl: base }).catch((error) => {
    logged(`Token: ${error.message}`);
    return null;
  });
  if (answer?.token) {
    await drawConnection(null, { ...fields, token: answer.token });
  }
});

onPressed("connection-organizations", async (value, fields) => {
  const token = String(fields.token ?? "");
  const found = token
    ? await orior.server
        .request("sonarlint/listUserOrganizations", { token, region: sonar.form?.region ?? "EU" })
        .catch(() => [])
    : [];
  const rows = (found ?? []).map((one) => item({ name: one.key, status: one.name, detail: one.description ?? "" }));
  await displayed("ask", {
    rows: rows.length ? [heading("Your organizations"), ...rows] : prose("No organizations were found for this token."),
  });
});

onPressed("connection-check", async (id) => {
  if (await started()) {
    const check = await orior.server
      .request("sonarlint/checkConnection", { connectionId: id })
      .catch((error) => ({ connectionId: id, success: false, reason: error.message }));
    sonar.checks.set(id, check ?? { connectionId: id, success: false });
  }
  await drawConnections();
});

onPressed("connection-remove", async (id) => {
  const one = connectionOf(id);
  if (one) {
    await confirmed(`Remove the connection ${connectionName(one)}?`, [action("Remove", "connection-removed", id)]);
  }
});

onConfirmed("connection-removed", async (id) => {
  const one = connectionOf(id);
  if (!one) {
    return;
  }
  await orior.secrets.write(tokenKey(one), null);
  await settingsChanged((settings) => {
    const retained = settings.connectedMode.connections;
    retained.sonarqube = (retained.sonarqube ?? []).filter((other) => other.connectionId !== id);
    retained.sonarcloud = (retained.sonarcloud ?? []).filter((other) => other.connectionId !== id);
    if (settings.connectedMode.project?.connectionId === id) {
      settings.connectedMode.project = {};
    }
  });
  sonar.checks.delete(id);
  await drawConnections();
});

orior.server.on("sonarlint/reportConnectionCheckResult", (check) => {
  sonar.checks.set(check.connectionId, check);
});

orior.server.on("sonarlint/notifyInvalidToken", async ({ connectionId }) => {
  sonar.checks.set(connectionId, { connectionId, success: false, reason: "The token is invalid" });
  await confirmed(`Connection to '${connectionId}' failed: Please verify your token.`, [
    action("Edit Connection", "connection-repaired", connectionId),
  ]);
});

onConfirmed("connection-repaired", async (id) => {
  const one = connectionOf(id);
  await connectionFormed(one?.cloud ?? false, one ? id : null);
});

orior.server.on("sonarlint/removeBindingsForDeletedConnections", (ids) =>
  settingsChanged((settings) => {
    if ((Array.isArray(ids) ? ids : []).includes(settings.connectedMode.project?.connectionId)) {
      settings.connectedMode.project = {};
    }
  }),
);

orior.server.on("sonarlint/openConnectionSettings", (cloud) => connectionFormed(Boolean(cloud), null));

// The connection that a request of the server names, as the settings would retain it.
function assistedConnection({ isSonarCloud, serverUrlOrOrganisationKey, region }) {
  return isSonarCloud
    ? {
        connectionId: serverUrlOrOrganisationKey,
        disableNotifications: false,
        organizationKey: serverUrlOrOrganisationKey,
        region: REGIONS[region] ?? region ?? "EU",
      }
    : {
        connectionId: serverUrlOrOrganisationKey,
        disableNotifications: false,
        serverUrl: serverUrlOrOrganisationKey,
      };
}

// A connection that the server asks for, as SonarQube opens an issue in the editor. The answer goes at once: the id
// of a connection that the settings hold to the same server or organization, or a refusal. A refusal shows the
// question, and its action adds the connection for the next request.
orior.server.on("sonarlint/assistCreatingConnection", async (request) => {
  await settingsRead();
  const { isSonarCloud, serverUrlOrOrganisationKey, token } = request;
  const held = connections().find((one) =>
    isSonarCloud ? one.organizationKey === serverUrlOrOrganisationKey : one.serverUrl === serverUrlOrOrganisationKey,
  );
  if (held) {
    return { newConnectionId: held.connectionId };
  }
  sonar.assisted = { isSonarCloud: Boolean(isSonarCloud), serverUrlOrOrganisationKey, region: request.region };
  sonar.assistedToken = token ?? null;
  const type = isSonarCloud ? "SonarQube Cloud organization" : "SonarQube Server instance";
  const warning = isSonarCloud
    ? ""
    : " Letting SonarQube for IDE connect to an untrusted SonarQube Server instance is potentially dangerous. If you don't trust this server, we recommend canceling this action and manually setting up Connected Mode.";
  await confirmed(
    `Do you trust this ${type}? Ensure that the requesting ${isSonarCloud ? "organization" : "server URL"} '${serverUrlOrOrganisationKey}' matches your ${type}.${warning}`,
    [action(`Connect to this ${type}`, "connection-assisted")],
  );
  throw new Error("Automatic Connection setup was cancelled by the user");
});

// The connection that the server asked for, added. The call saves it with the token of the request or of the
// keychain, or shows the form where neither holds one.
onConfirmed("connection-assisted", async () => {
  const assisted = sonar.assisted;
  if (!assisted) {
    return;
  }
  const one = assistedConnection(assisted);
  const token = sonar.assistedToken || (await orior.secrets.read(tokenKey(one)).catch(() => null));
  sonar.assisted = null;
  sonar.assistedToken = null;
  if (!token) {
    sonar.form = { cloud: assisted.isSonarCloud, previous: null, region: one.region ?? "EU", notifications: true };
    await drawConnection("Enter a token for this connection", {
      serverUrl: one.serverUrl ?? "",
      organizationKey: one.organizationKey ?? "",
      token: "",
      connectionId: one.connectionId,
    });
    return;
  }
  const failed = await connectionSaved(one, token, null);
  if (failed) {
    await told(failed, true);
    return;
  }
  await drawConnections();
});
