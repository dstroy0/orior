// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

// The binding of the tree to a project of a connection. The reader chooses it from the connection's projects, or finds
// it from the suggestions that the server makes. The team shares it as a file of the tree.

// The folder URI that names the tree, as the server first names it.
async function folderUri() {
  return sonar.folder;
}

// The tree bound to the project `projectKey` of the connection `connectionId`.
async function boundTo(connectionId, projectKey) {
  await settingsChanged((settings) => {
    settings.connectedMode.project = { connectionId, projectKey };
  });
  await drawConnections();
}

// The panel that the reader chooses a binding in: a connection, then one of its projects. A press on a project binds
// the tree to it. The field binds the tree to the project of the key that the reader types.
async function drawBinding(connectionId, message) {
  const all = connections();
  if (!all.length) {
    await displayed("binding", {
      actions: [
        action("Connect to SonarQube Server", "connection-new", "server"),
        action("Connect to SonarQube Cloud", "connection-new", "cloud"),
      ],
      rows: [heading("Binding"), ...prose("No connection is made yet.")],
    });
    return;
  }
  const chosenId = connectionId ?? sonar.settings.connectedMode.project?.connectionId ?? all[0].connectionId;
  sonar.binding = { connectionId: chosenId };
  const pick = all.map((one) =>
    item({
      name: connectionName(one),
      status: one.connectionId === chosenId ? "(chosen)" : "",
      command: "binding-connection",
      value: one.connectionId,
    }),
  );
  let projects = [];
  if (await started()) {
    const found = await orior.server
      .request("sonarlint/getRemoteProjectsForConnection", { connectionId: chosenId })
      .catch((error) => {
        message = error.message;
        return {};
      });
    projects = Object.entries(found ?? {})
      .sort(([, one], [, other]) => String(one).localeCompare(String(other)))
      .map(([key, name]) =>
        item({ name, status: key, command: "binding-project", value: { connectionId: chosenId, projectKey: key } }),
      );
  }
  await displayed("binding", {
    actions: [action("Bind by Key", "binding-key")],
    rows: [
      heading("Bind the tree to a project"),
      ...(message ? failure(message) : []),
      ...pick,
      field("key", "Project key", "", "binding-key"),
      ...(projects.length ? projects : prose("No projects were found for this connection.")),
    ],
  });
}

onPressed("binding-edit", () => drawBinding(null));

onPressed("binding-connection", (id) => drawBinding(id));

// The tree bound to the project of a row's value, `{connectionId, projectKey}`, and the panel that offered it hidden.
async function projectBound(value, panel) {
  if (value?.connectionId && value?.projectKey) {
    await boundTo(String(value.connectionId), String(value.projectKey));
    await orior.panels.hide(panel);
  }
}

onPressed("binding-project", (value) => projectBound(value, "binding"));

onPressed("binding-key", async (value, fields) => {
  const key = String(fields.key ?? "").trim();
  const connectionId = sonar.binding?.connectionId;
  if (key && connectionId) {
    await projectBound({ connectionId, projectKey: key }, "binding");
  }
});

onPressed("binding-remove", () =>
  confirmed("Remove the binding of the tree?", [action("Remove Binding", "binding-removed")]),
);

onConfirmed("binding-removed", async () => {
  await settingsChanged((settings) => {
    settings.connectedMode.project = {};
  });
  await drawConnections();
});

// The bindings the server suggests offered: the one bound where the reader takes it.
async function suggestionsOffered(suggestions) {
  const all = Object.values(suggestions ?? {}).flat();
  if (!all.length) {
    await told("No binding suggestions were found for the tree.");
    return;
  }
  const rows = all.map((one) =>
    item({
      name: one.sonarProjectName || one.sonarProjectKey,
      status: `${one.sonarProjectKey} | ${one.connectionId}`,
      command: "binding-project",
      value: { connectionId: one.connectionId, projectKey: one.sonarProjectKey },
    }),
  );
  await displayed("binding", {
    actions: [action("Choose Manually", "binding-edit")],
    rows: [heading("Suggested bindings"), ...rows],
  });
}

orior.server.on("sonarlint/suggestBinding", ({ suggestions }) => {
  if (!bound()) {
    return suggestionsOffered(suggestions);
  }
  return null;
});

// The bindings that the server suggests for each connection, offered.
async function bindingsSuggested() {
  if (!(await started())) {
    return;
  }
  const folder = await folderUri();
  const suggestions = {};
  // The server answers each connection on its own, and the requests go together for that reason.
  const answers = await Promise.all(
    connections().map((one) =>
      orior.server
        .request("sonarlint/getBindingSuggestion", { configScopeId: folder, connectionId: one.connectionId })
        .catch(() => null),
    ),
  );
  for (const found of answers) {
    for (const [scope, list] of Object.entries(found?.suggestions ?? {})) {
      suggestions[scope] = [...(suggestions[scope] ?? []), ...list];
    }
  }
  await suggestionsOffered(suggestions);
}

onPressed("binding-auto", () => bindingsSuggested());

// The connections that the shared configuration of the tree suggests, each shown in the question's panel. A press on
// one makes it where the reader takes it, and then the binding that it names.
orior.server.on("sonarlint/suggestConnection", async ({ suggestionsByConfigScopeId }) => {
  sonar.suggestions = Object.values(suggestionsByConfigScopeId ?? {})
    .flat()
    .map(({ connectionSuggestion }) => connectionSuggestion);
  const rows = sonar.suggestions.flatMap((suggestion, at) => {
    const cloud = suggestion.organization !== undefined && suggestion.organization !== null;
    const where = cloud
      ? `SonarQube Cloud organization '${suggestion.organization}'`
      : `SonarQube Server '${suggestion.serverUrl}'`;
    return [
      ...prose(
        `A Connected Mode configuration file is available to bind the tree to ${where}, project '${suggestion.projectKey}'. Do you want to use this configuration file to bind this project?`,
      ),
      item({ name: "Use Configuration", status: suggestion.projectKey, command: "connection-suggested", value: at }),
    ];
  });
  if (rows.length) {
    await confirmed("", [], rows);
  }
});

// A connection that the shared configuration suggests: its form shown, its token left to the reader. The tree binds
// to the suggested project as the reader saves the connection.
onConfirmed("connection-suggested", async (at) => {
  const suggestion = sonar.suggestions[Number(at)];
  if (!suggestion) {
    return;
  }
  const cloud = suggestion.organization !== undefined && suggestion.organization !== null;
  sonar.suggested = suggestion;
  sonar.form = {
    cloud,
    previous: null,
    region: REGIONS[suggestion.region] ?? suggestion.region ?? "EU",
    notifications: true,
  };
  await drawConnection("Enter a token to make the suggested connection; the tree is bound as it is saved", {
    serverUrl: suggestion.serverUrl ?? "",
    organizationKey: suggestion.organization ?? "",
    token: "",
    connectionId: "",
  });
});

// A binding that the server asks for, as SonarQube opens an issue of a project in the editor. The answer goes at once:
// the tree's folder where the tree is bound to the project, or a refusal. A refusal shows the question, and its action
// binds the tree for the next request.
orior.server.on("sonarlint/assistBinding", async ({ connectionId, projectKey }) => {
  await (sonar.settings ? null : settingsRead());
  const project = sonar.settings.connectedMode.project ?? {};
  if (project.connectionId === connectionId && project.projectKey === projectKey) {
    return { configurationScopeId: await folderUri() };
  }
  await confirmed(`Bind the tree to the project '${projectKey}' of the connection '${connectionId}'?`, [
    action("Bind", "binding-assisted", { connectionId, projectKey }),
  ]);
  throw new Error("Binding was cancelled by the user");
});

onConfirmed("binding-assisted", (value) => projectBound(value, "binding"));

// The binding of the tree shared: the file of the Connected Mode configuration, written as the reader takes it.
async function configurationShared() {
  if (!bound() || !(await started())) {
    return;
  }
  const folder = await folderUri();
  const answer = await orior.server
    .request("sonarlint/getSharedConnectedModeFileContent", { configScopeId: folder })
    .catch((error) => {
      logged(`Sharing Connected Mode configuration failed: ${error.message}`);
      return null;
    });
  if (!answer?.jsonFileContent) {
    await told("Failed to create SonarQube for IDE Connected Mode configuration file.", true);
    return;
  }
  const solutions = (await orior.tree.files().catch(() => []))
    .filter((path) => path.endsWith(".sln"))
    .map((path) =>
      path
        .split("/")
        .pop()
        .replace(/\.sln$/, ""),
    );
  const name = solutions.length === 1 ? `${solutions[0]}.json` : "connectedMode.json";
  sonar.share = { name, content: answer.jsonFileContent };
  await confirmed(`Share the Connected Mode configuration as .sonarlint/${name}, to be committed with the tree?`, [
    action("Share", "binding-shared"),
  ]);
}

onPressed("binding-share", () => configurationShared());

onConfirmed("binding-shared", async () => {
  const share = sonar.share;
  sonar.share = null;
  if (share) {
    await orior.files.write(`.sonarlint/${share.name}`, share.content);
    await told("SonarQube for IDE Connected Mode configuration file was created.");
  }
});

orior.server.on("sonarlint/submitNewCodeDefinition", (definition) => {
  sonar.newCode.set(definition.folderUri, definition);
});

orior.server.on("sonarlint/setReferenceBranchNameForFolder", ({ folderUri: folder, branchName }) => {
  sonar.branches.set(folder, branchName ?? null);
});
