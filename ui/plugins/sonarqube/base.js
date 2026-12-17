// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

// SonarQube: the analysis of SonarQube for IDE run on the tree. Its language server and analyzers start as the first
// file opens. The plugin finds them through the toolchain sonarqube-ide. This plugin answers what the server asks the
// editor, keeps its settings and tokens, and draws what it says in panels. The files of this plugin share one scope.
// This one holds what they all keep, and the helpers that they share.
//
// A panel is the window's own form: a title, tabs, actions and rows. A press on a row, a tab or an action sends its
// command to the handler of `orior.commands.on`, with the value and the panel's fields. No handler waits on the reader.
// A question is a panel whose actions do what the answer asks for.

// What the plugin holds while it runs. The host stops after a quiet, and the plugin keeps each member through the stop
// but those that UNKEPT names. A row's value points into the lists below, and so those lists outlive the host.
const sonar = {
  // the settings as read, the defaults filled in
  settings: null,
  // the tree's paths of the files the editor holds open
  open: new Set(),
  // the server: started, or the start under way
  started: false,
  starting: null,
  // the folder URI the server names the tree by, as it first names it
  folder: null,
  // what the server reports as its work, by task, and the lines of its log
  progress: new Map(),
  log: [],
  // the findings the server publishes: the issues of a file's problems, and beside them its hotspots, taint
  // vulnerabilities and dependency risks, by file URI
  issues: new Map(),
  hotspots: new Map(),
  taints: new Map(),
  risks: new Map(),
  // the filter that the findings panel shows by, the findings that it lists, and the key of the finding last shown
  filter: "all",
  listed: [],
  selected: null,
  // the analyzers the server holds and how each is
  statuses: [],
  // the last check of each connection, by its id
  checks: new Map(),
  // the new code that each folder holds to, and the branch that the plugin compares each against, by folder URI
  newCode: new Map(),
  branches: new Map(),
  // the rules, by language, as the server last listed them, and the filter, the language and the key the panel shows
  rules: null,
  ruleFilter: null,
  ruleLanguage: null,
  ruleKey: null,
  // the rule last described, its tab and the context of each tab
  rule: null,
  ruleTab: 0,
  ruleContexts: {},
  // the issue whose locations the panel shows, and the files that hold its marks
  located: null,
  markedPaths: [],
  // the groups of duplicated blocks last read from the server, each its blocks
  duplications: null,
  // the connection that the reader chose in the panel of connections
  connection: null,
  // the connection form: whether it is for SonarQube Cloud, the connection it edits, its region and its notifications
  form: null,
  // the connection that the server asks for and its token, the connections that the tree's shared configuration
  // suggests, and the suggestion the reader took
  assisted: null,
  assistedToken: null,
  suggestions: [],
  suggested: null,
  // the connection that the binding panel lists the projects of, and the file that a share writes
  binding: null,
  share: null,
  // the status change that its panel shows
  changing: null,
  // the files that a scan for hotspots waits to analyze, and the compilation databases the panel lists
  scan: [],
  compiles: [],
  // the settings panel's choices before a save
  draft: null,
  // the certificate that waits on the reader's trust
  certificate: null,
};

// The members of `sonar` that a stop of the host does not keep. The plugin reads the settings again, a start makes
// the start again, and the server lists the rules again. The state goes to a file, and a token must stay out of it.
const UNKEPT = new Set(["settings", "started", "starting", "rules", "assistedToken"]);

// The panels that this plugin shows, each by the id that it shows it with.
const PANELS = {
  findings: "SonarQube Findings",
  duplications: "SonarQube Duplications",
  rules: "SonarQube Rules",
  rule: "SonarQube Rule",
  locations: "SonarQube Locations",
  connections: "SonarQube Connections",
  connection: "SonarQube Connection",
  binding: "SonarQube Binding",
  status: "SonarQube Status Change",
  compile: "SonarQube Compilation Database",
  languages: "SonarQube Languages",
  output: "SonarQube Output",
  settings: "SonarQube Settings",
  ask: "SonarQube",
};

// The bounds of the panel form, as the window holds them (scripts.h). They are the tabs and the actions of a panel,
// its rows, and the bytes of each text with its end. A text past its bound ends in "...". A panel past its rows keeps
// the first of them. The window refuses a value of more bytes than PANEL.value. A long value goes as a place in a list
// of `sonar` for that reason.
const PANEL = { parts: 8, rows: 4096, title: 128, label: 64, name: 256, detail: 512, command: 128, value: 512 };

// The characters of one line of prose in a panel.
const WRAP = 100;

// The max lines of the server's log retained.
const LOG_LINES = 5000;

const encoder = new TextEncoder();

// `text` as one line of fewer bytes than `bytes`: its line ends a space each, and "..." at its end where the call
// cuts it.
function line(text, bytes) {
  // each run of whitespace that holds a line break becomes one space, in one pass over the text
  const whole = String(text ?? "").replace(/\s+/g, (run) => (/[\r\n]/.test(run) ? " " : run));
  if (encoder.encode(whole).length < bytes) {
    return whole;
  }
  let kept = "";
  let used = 0;
  for (const character of whole) {
    const size = encoder.encode(character).length;
    if (used + size + 4 > bytes) {
      break;
    }
    kept += character;
    used += size;
  }
  return kept + "...";
}

// The lines of `text` of WRAP characters at most, each cut at a space where one is.
function wrapped(text) {
  const lines = [];
  let current = "";
  for (const word of String(text ?? "")
    .split(/\s+/)
    .filter(Boolean)) {
    let rest = word;
    while (rest.length > WRAP) {
      if (current) {
        lines.push(current);
        current = "";
      }
      lines.push(rest.slice(0, WRAP));
      rest = rest.slice(WRAP);
    }
    if (current && current.length + 1 + rest.length > WRAP) {
      lines.push(current);
      current = rest;
    } else {
      current = current ? `${current} ${rest}` : rest;
    }
  }
  if (current) {
    lines.push(current);
  }
  return lines;
}

// A heading's row: its name, and its status quieter after it. A press sends `command` with `value` where it has one.
function heading(name, status = "", command = "", value = null) {
  return {
    type: "heading",
    name: line(name, PANEL.name),
    status: line(status, PANEL.name),
    command: line(command, PANEL.command),
    ...(value === null ? {} : { value }),
  };
}

// An item's row: its dot, in the error's color where it failed, its name, its status and its detail. A press sends
// `command` with `value` where it has one.
function item({ name, status = "", detail = "", command = "", value = null, failed = false }) {
  return {
    type: "item",
    name: line(name, PANEL.name),
    status: line(status, PANEL.name),
    detail: line(detail, PANEL.detail),
    command: line(command, PANEL.command),
    failed: Boolean(failed),
    ...(value === null ? {} : { value }),
  };
}

// A field's row: its key `name`, its label and the text the reader types, stars where it is secret. Enter sends
// `command` with the panel's fields.
function field(name, label, text, command = "", secret = false) {
  return {
    type: "field",
    name: line(name, PANEL.name),
    status: line(label, PANEL.name),
    detail: line(text, PANEL.detail),
    command: line(command, PANEL.command),
    secret: Boolean(secret),
  };
}

// An action of the panel's head, or a tab, lit where `chosen`: its label, and the command a press sends with `value`.
function action(label, command, value = null, chosen = false) {
  return {
    label: line(label, PANEL.label),
    command: line(command, PANEL.command),
    chosen: Boolean(chosen),
    ...(value === null ? {} : { value }),
  };
}

// The rows of prose `text`: a quiet line for each line of WRAP characters. A press on a line sends `command` with
// `value` where the caller gives a command.
function prose(text, command = "", value = null) {
  return wrapped(text).map((one) => heading("", one, command, value));
}

// The rows of `text` that tells of a failure: its first line an item that failed, and the rest prose.
function failure(text) {
  const lines = wrapped(text);
  return lines.map((one, at) => (at === 0 ? item({ name: one, failed: true }) : heading("", one)));
}

// The characters that HTML writes as entities, by the entity's name.
const ENTITIES = { amp: "&", lt: "<", gt: ">", quot: '"', apos: "'", nbsp: " " };

// `text` with each entity of HTML read as its character.
function decoded(text) {
  return String(text ?? "").replace(/&(#x[0-9a-f]+|#\d+|[a-z]+);/gi, (whole, name) => {
    if (name[0] !== "#") {
      return ENTITIES[name.toLowerCase()] ?? whole;
    }
    const code = name[1] === "x" || name[1] === "X" ? Number.parseInt(name.slice(2), 16) : Number(name.slice(1));
    return Number.isFinite(code) && code > 0 && code <= 0x10ffff ? String.fromCodePoint(code) : whole;
  });
}

// The text with every tag taken out. One pass can join the parts of two tags into a new one. Thus the call takes them
// out again until the text holds none.
function tagsStripped(text) {
  let before = "";
  let after = text;
  while (after !== before) {
    before = after;
    after = tagsOnce(before);
  }
  return after;
}

// The text with each tag of one pass taken out: a < and the text to the first > after it. A < that no > follows
// stays, with the text after it. The walk reads each byte once.
function tagsOnce(text) {
  let kept = "";
  let at = 0;
  let open = text.indexOf("<");
  let close = open < 0 ? -1 : text.indexOf(">", open + 1);
  while (close >= 0) {
    kept += text.slice(at, open);
    at = close + 1;
    open = text.indexOf("<", at);
    close = open < 0 ? -1 : text.indexOf(">", open + 1);
  }
  return kept + text.slice(at);
}

// The rows of an HTML text, as the server describes a rule. A heading gives a heading row, a paragraph or an item of
// a list gives prose, and a line of code gives a row. The tags go, and the entities become their characters.
function htmlRows(html) {
  const code = [];
  let text = String(html ?? "").replace(/<pre\b[^>]*>([\s\S]*?)<\/pre>/gi, (whole, inner) => {
    code.push(inner);
    return `\n\uE000${code.length - 1}\uE000\n`;
  });
  text = text
    .replace(/[ \t\r\n]+/g, " ")
    .replace(/\n?\uE000(\d+)\uE000\n?/g, "\n\uE000$1\uE000\n")
    .replace(/<h[1-6]\b[^>]*>([\s\S]*?)<\/h[1-6]>/gi, "\n\uE001$1\n")
    .replace(/<li\b[^>]*>/gi, "\n- ")
    .replace(/<\/?(?:p|div|br|ul|ol|li|tr|table|section|main|blockquote)\b[^>]*>/gi, "\n");
  text = tagsStripped(text);
  const rows = [];
  for (const piece of text.split("\n")) {
    const kept = piece.trim();
    const place = /^\uE000(\d+)\uE000$/.exec(kept);
    if (place) {
      const lines = decoded(tagsStripped(code[Number(place[1])])).split(/\r?\n/);
      while (lines.length && !lines.at(-1).trim()) {
        lines.pop();
      }
      rows.push(...lines.map((one) => heading("", one.replaceAll("\t", "    "))));
    } else if (kept.startsWith("\uE001")) {
      rows.push(heading(decoded(kept.slice(1)).trim()));
    } else if (kept) {
      rows.push(...prose(decoded(kept)));
    }
  }
  return rows;
}

// The whole path a file URI names, its characters unescaped, a drive's path without the slash before it.
function pathOfUri(uri) {
  const rest = decodeURIComponent(String(uri ?? "").replace(/^file:\/\//, ""));
  return /^\/[A-Za-z]:/.test(rest) ? rest.slice(1) : rest;
}

// The file URI of a whole path.
function uriOfPath(path) {
  const forward = String(path).replaceAll("\\", "/");
  const rooted = /^[A-Za-z]:/.test(forward) ? `/${forward}` : forward;
  return `file://${rooted
    .split("/")
    .map((part, at) => (at === 1 && /^[A-Za-z]:$/.test(part) ? part : encodeURIComponent(part)))
    .join("/")}`;
}

// The tree's path of the file a URI names, null outside the tree.
async function treePathOf(uri) {
  return orior.tree.relative(pathOfUri(uri));
}

// The URI of a file of the tree, by its path in the tree.
function uriInTree(path) {
  const top = sonar.folder ? pathOfUri(sonar.folder).replace(/\/$/, "") : "";
  return uriOfPath(top ? `${top}/${path}` : path);
}

// A line retained in the server's log.
function logged(text) {
  sonar.log.push(`[${new Date().toISOString().slice(11, 19)}] ${text}`);
  if (sonar.log.length > LOG_LINES) {
    sonar.log.splice(0, sonar.log.length - LOG_LINES);
  }
}

// A panel of this plugin displayed, by its id: its tabs, its actions and its rows, each kept to the form's bounds.
async function displayed(id, { tabs = [], actions = [], rows = [] } = {}) {
  await orior.panels.show(id, {
    title: line(PANELS[id] ?? id, PANEL.title),
    tabs: tabs.slice(0, PANEL.parts),
    actions: actions.slice(0, PANEL.parts),
    rows: rows.slice(0, PANEL.rows),
  });
}

// What a command pressed in a panel runs, by the command's name. The run gets the press's value and the panel's fields.
function onPressed(command, run) {
  orior.commands.on(command, (value, fields) => run(value, fields ?? {}));
}

// What a command pressed in the question's panel runs. The question goes first, and then the run.
function onConfirmed(command, run) {
  onPressed(command, async (value, fields) => {
    await orior.panels.hide("ask");
    await run(value, fields);
  });
}

// `text` told in the question's panel, as a failure where `failed`.
async function told(text, failed = false) {
  await displayed("ask", { rows: failed ? failure(text) : prose(text) });
}

// A question shown in its panel: its text, an action for each answer, and Dismiss. Each answer's command does what the
// answer asks for, and no caller waits on it.
async function confirmed(text, answers, rows = []) {
  await displayed("ask", {
    rows: [...prose(text), ...rows],
    actions: [...answers, action("Dismiss", "ask-dismiss")],
  });
}

onPressed("ask-dismiss", () => orior.panels.hide("ask"));

// The bytes of JSON that the window reads back as the state, less a margin for the text that it writes round the
// state. CLI_SCRIPTS_STATE_MAX of scripts.c gives the bytes.
const STATE_BYTES = (1 << 20) - 4096;

// The members of `sonar` that the state lets go, in this order, until its JSON is less than STATE_BYTES. The plugin
// reads or draws each of them again, and the server publishes its findings again as it analyzes.
const STATE_DROPPED = ["log", "rule", "duplications", "listed", "located", "issues", "hotspots", "taints", "risks"];

// The members of `sonar` that the host keeps through a stop, as JSON: each map as its entries, each set as its items.
orior.saveState(() => {
  const kept = Object.fromEntries(
    Object.entries(sonar)
      .filter(([name]) => !UNKEPT.has(name))
      .map(([name, value]) => {
        if (value instanceof Map) {
          return [name, { map: [...value] }];
        }
        return [name, value instanceof Set ? { set: [...value] } : value];
      }),
  );
  for (const name of STATE_DROPPED) {
    if (encoder.encode(JSON.stringify(kept)).length < STATE_BYTES) {
      break;
    }
    delete kept[name];
  }
  return kept;
});

// The members that the last stop kept, back in `sonar` as they were.
for (const [name, value] of Object.entries(orior.state ?? {})) {
  if (!(name in sonar) || UNKEPT.has(name)) {
    continue;
  }
  if (sonar[name] instanceof Map) {
    sonar[name] = new Map(Array.isArray(value?.map) ? value.map : []);
  } else if (sonar[name] instanceof Set) {
    sonar[name] = new Set(Array.isArray(value?.set) ? value.set : []);
  } else {
    sonar[name] = value;
  }
}
