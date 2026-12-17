// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

// The rules: every rule of every language that the server holds. The settings turn each on or off against its default.
// The panel finds each by its key, and describes it as the server describes it.

// A word as a capitalized label.
function capitalized(word) {
  const text = String(word ?? "")
    .toLocaleLowerCase("en-us")
    .replaceAll("_", " ");
  return text.charAt(0).toUpperCase() + text.slice(1);
}

// The rows of the rule's taxonomy: its clean code attribute and impacts, or its type and severity.
function taxonomy(rule) {
  const details = rule.severityDetails ?? rule;
  const impacts = Object.entries(details.impacts ?? {});
  if (impacts.length) {
    return [
      heading(`${details.cleanCodeAttributeCategory} issue`, details.cleanCodeAttribute),
      ...impacts.map(([quality, severity]) => heading(capitalized(quality), capitalized(severity))),
    ];
  }
  return details.type ? [heading(capitalized(details.type), capitalized(details.severity))] : [];
}

// The rows of a tab's contexts: an item for each context, the chosen one lit, and then the chosen context's
// description. The tab's default context goes first where the reader chose none.
function contexts(tab) {
  const all = tab.ruleDescriptionTabContextual ?? [];
  const chosenKey = sonar.ruleContexts[tab.title] ?? (tab.defaultContextKey || "others");
  const chosen = all.find((one) => String(one.contextKey) === chosenKey) ?? all[0];
  const title = tab.title.endsWith("?") ? tab.title.slice(0, -1) : tab.title;
  const choices = all.map((one) =>
    item({
      name: one.displayName,
      status: one === chosen ? "(displayed)" : "",
      command: "rule-context",
      value: String(one.contextKey),
    }),
  );
  if (!chosen) {
    return choices;
  }
  const named = chosen.contextKey === "others" ? [] : [heading(`${title} in ${chosen.displayName}`)];
  return [...choices, ...named, ...htmlRows(chosen.htmlContent)];
}

// The rows of the rule's description: those of its chosen tab, or of the one description where it has no tabs.
function described(rule) {
  const tabs = rule.htmlDescriptionTabs ?? [];
  if (!tabs.length) {
    return htmlRows(rule.htmlDescription);
  }
  const tab = tabs[Math.min(sonar.ruleTab, tabs.length - 1)];
  return tab.hasContextualInformation ? contexts(tab) : htmlRows(tab.ruleDescriptionTabNonContextual?.htmlContent);
}

// The rows of the rule's parameters, each with what the settings set it to.
function parameters(rule) {
  if (!rule.parameters?.length) {
    return [];
  }
  const set = sonar.settings?.rules?.[rule.key]?.parameters ?? {};
  return [
    heading("Parameters"),
    ...prose(
      "Following parameter values can be set in the rules of the SonarQube settings. In connected mode, server side configuration overrides local settings.",
    ),
    ...rule.parameters.map((one) =>
      item({
        name: one.name,
        status: `${set[one.name] ?? one.defaultValue ?? ""}${one.name in set ? "" : " (default)"}`,
        detail: one.description,
      }),
    ),
  ];
}

// The rule last described drawn in its panel: its description's tabs as the panel's tabs, and the actions that turn it
// on or off.
async function drawRule() {
  const rule = sonar.rule;
  if (!rule) {
    return;
  }
  const taint = rule.isTaint
    ? prose(
        "This injection vulnerability was detected by the latest SonarQube (Server, Cloud) analysis. SonarQube for IDE fetches and reports it in your local code to help you investigate it and fix it, but cannot tell you whether you successfully fixed it. To verify your fix, please ensure the code containing your fix is analyzed by SonarQube (Server, Cloud).",
      )
    : [];
  const hotspot =
    rule.isHotspot || /hotspot/i.test(rule.severityDetails?.type ?? rule.type ?? "")
      ? prose(
          "A security hotspot highlights security-sensitive code that requires review: whether it is safe or must be fixed is for the reviewer to decide.",
        )
      : [];
  const level = ruleLevel(rule.key);
  const actions = [
    level === "off" ? action("Activate", "rule-on", rule.key) : action("Deactivate", "rule-off", rule.key),
    ...(level ? [action("Reset", "rule-reset", rule.key)] : []),
  ];
  const tabs = (rule.htmlDescriptionTabs ?? []).map((tab, at) =>
    action(tab.title, "rule-tab", at, at === sonar.ruleTab),
  );
  await displayed("rule", {
    tabs,
    actions,
    rows: [
      heading(rule.name, rule.key),
      ...taxonomy(rule),
      ...taint,
      ...hotspot,
      ...described(rule),
      ...parameters(rule),
    ],
  });
}

// A rule described in its panel, as the server describes it, its first tab chosen.
async function ruleShown(rule) {
  sonar.rule = rule;
  sonar.ruleTab = 0;
  sonar.ruleContexts = {};
  await drawRule();
}

orior.server.on("sonarlint/showRuleDescription", (rule) => ruleShown(rule));

onPressed("rule-tab", async (at) => {
  sonar.ruleTab = Number(at) || 0;
  await drawRule();
});

onPressed("rule-context", async (key) => {
  const tab = sonar.rule?.htmlDescriptionTabs?.[sonar.ruleTab];
  if (tab) {
    sonar.ruleContexts[tab.title] = String(key);
  }
  await drawRule();
});

// Whether the settings turn a rule on or off, null where they leave it at its default.
function ruleLevel(key) {
  return sonar.settings?.rules?.[key]?.level ?? null;
}

// A rule turned on or off: kept against its default where the plugin knows its default, and set outright where it knows
// only its key.
async function ruleToggled(key, level, activeByDefault) {
  await settingsChanged((settings) => {
    const rules = { ...settings.rules };
    if (activeByDefault === undefined || (level === "on" && !activeByDefault) || (level === "off" && activeByDefault)) {
      rules[key] = { ...rules[key], level };
    } else {
      delete rules[key];
    }
    settings.rules = rules;
  });
}

// The default of a rule as last listed, undefined where the plugin does not know it.
function ruleDefault(key) {
  for (const list of Object.values(sonar.rules ?? {})) {
    const found = list.find((one) => one.key.toUpperCase() === String(key).toUpperCase());
    if (found) {
      return found.activeByDefault;
    }
  }
  return undefined;
}

// A rule deactivated from an issue's action, and the reader offered to undo it.
async function ruleDeactivated(key) {
  await ruleToggled(key, "off");
  await confirmed(`Sonar rule ${key} is now disabled in your local environment`, [
    action("Undo", "rule-undo", key),
    action("Show All Rules", "rules-shown", key),
  ]);
}

onConfirmed("rule-undo", (key) => ruleToggled(key, "on"));

onConfirmed("rules-shown", (key) => drawRules(null, key));

// The rules listed in their panel by language: all, or those on or off as `filter` names. Where the caller names a rule
// `key`, it shows first among them. A press on a rule describes it.
async function drawRules(filter, key) {
  if (!(await started())) {
    return;
  }
  sonar.ruleFilter = filter;
  sonar.ruleKey = key ?? null;
  sonar.rules = await orior.server.request("sonarlint/listAllRules", null).catch(() => sonar.rules ?? {});
  const wanted = key ? String(key).toUpperCase() : null;
  const sections = Object.keys(sonar.rules)
    .sort((one, other) => one.localeCompare(other))
    .flatMap((language) => {
      const rows = sonar.rules[language]
        .map((rule) => ({ rule, on: (ruleLevel(rule.key) ?? (rule.activeByDefault ? "on" : "off")) === "on" }))
        .filter(
          ({ rule, on }) =>
            (!wanted || rule.key.toUpperCase() === wanted) && (filter === null || (filter === "on") === on),
        )
        .map(({ rule, on }) =>
          item({
            name: rule.key,
            status: `${on ? "On" : "Off"}${ruleLevel(rule.key) ? "" : " (default)"}`,
            detail: rule.name,
            command: "rule-describe",
            value: rule.key,
          }),
        );
      return rows.length ? [heading(language), ...rows] : [];
    });
  await displayed("rules", {
    tabs: [
      action("All", "rules-filter", "", filter === null),
      action("Active", "rules-filter", "on", filter === "on"),
      action("Inactive", "rules-filter", "off", filter === "off"),
    ],
    actions: [action("Find", "rules-find")],
    rows: [
      field("key", "Rule key, as python:S1481", key ?? "", "rules-find"),
      ...(sections.length ? sections : prose("No rule matches.")),
    ],
  });
}

onPressed("rules-filter", (value) => drawRules(value === "" ? null : value, sonar.ruleKey));

onPressed("rules-find", (value, fields) => drawRules(sonar.ruleFilter, String(fields.key ?? "").trim() || null));

// A rule turned on, off or back to its default from its panel, the panel and the list drawn again.
async function ruleRedrawn(key) {
  if (sonar.rule?.key === key) {
    await drawRule();
  }
  await drawRules(sonar.ruleFilter, sonar.ruleKey);
}

onPressed("rule-on", async (key) => {
  await ruleToggled(key, "on", ruleDefault(key));
  await ruleRedrawn(key);
});

onPressed("rule-off", async (key) => {
  await ruleToggled(key, "off", ruleDefault(key));
  await ruleRedrawn(key);
});

onPressed("rule-reset", async (key) => {
  await settingsChanged((settings) => {
    const rules = { ...settings.rules };
    delete rules[key];
    settings.rules = rules;
  });
  await ruleRedrawn(key);
});

// A rule of the list described: the plugin asks the server for its description through its command.
onPressed("rule-describe", async (key) => {
  await orior.server
    .request("workspace/executeCommand", { command: "SonarLint.OpenStandaloneRuleDesc", arguments: [key] })
    .catch((error) => logged(error.message));
});
