// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

// The files that the server asks about: which the editor holds open, which git ignores, and which the settings exclude
// from analysis. Also the files of the tree that it binds a folder by.

// The names of the files that the plugin finds a folder's binding to a project from.
const SCANNER_PROPERTIES = "sonar-project.properties";
const AUTOSCAN_PROPERTIES = ".sonarcloud.properties";

// The max files that a scan for hotspots takes before it asks the reader, and the largest file that it reads.
const SCAN_FILES_MAX = 1000;
const SCAN_FILE_BYTES = 500000;

// A glob of the settings as a pattern: `**` any folders, `*` any characters but `/`, `?` any character. The pattern of
// the run of stars at `at` in the glob. Also the place after the run, and after the slash that a `**` folder takes with
// it.
function starsPattern(glob, at) {
  const before = glob[at - 1];
  let end = at + 1;
  while (glob[end] === "*") {
    end += 1;
  }
  const after = glob[end];
  if (end - at > 1 && (before === "/" || before === undefined) && (after === "/" || after === undefined)) {
    return { pattern: "((?:[^/]*(?:/|$))*)", next: end + 1 };
  }
  return { pattern: "([^/]*)", next: end };
}

function globPattern(glob) {
  if (/^\*\*\/\*\.[a-z0-9]{1,6}$/.test(glob)) {
    return String.raw`\.${glob.slice(5)}$`;
  }
  const special = new Set([".", "+", "/", "|", "$", "^", "(", ")", "=", "!", ","]);
  let pattern = "";
  let at = 0;
  while (at < glob.length) {
    const character = glob[at];
    if (character === "*") {
      const stars = starsPattern(glob, at);
      pattern += stars.pattern;
      at = stars.next;
      continue;
    }
    if (special.has(character)) {
      pattern += "\\" + character;
    } else if (character === "?") {
      pattern += ".";
    } else {
      pattern += character;
    }
    at += 1;
  }
  return `^${pattern}$`;
}

// Whether any of the globs matches a URI's path, case aside. None matches where there are none.
function globbed(uri, globs) {
  const retained = globs.map((one) => one.trim()).filter(Boolean);
  if (!retained.length) {
    return false;
  }
  const path = decodeURIComponent(String(uri).replace(/^file:\/\//, ""));
  return new RegExp(retained.map(globPattern).join("|"), "i").test(path);
}

// The globs the settings exclude from analysis while a folder is bound to no project.
function excludedGlobs() {
  return String(sonar.settings?.analysisExcludesStandalone ?? "").split(",");
}

// Whether the tree is bound to a project.
function bound() {
  return Boolean(sonar.settings?.connectedMode?.project?.projectKey);
}

orior.on("open", ({ path }) => {
  if (path) {
    sonar.open.add(path);
  }
});

orior.on("close", ({ path }) => {
  sonar.open.delete(path);
});

// Whether the editor holds open the file a URI names.
async function openInEditor(uri) {
  const path = await treePathOf(uri);
  return path !== null && sonar.open.has(path);
}

orior.server.on("sonarlint/isOpenInEditor", (uri) => openInEditor(uri));

orior.server.on("sonarlint/isIgnoredByScm", async (uri) => {
  const path = await treePathOf(uri);
  return path === null ? false : orior.git.ignored(path);
});

orior.server.on("sonarlint/shouldAnalyseFile", async ({ uri }) => {
  if (!(await openInEditor(uri))) {
    return { shouldBeAnalysed: false, reason: "Skipping analysis for the file preview: " };
  }
  if (bound()) {
    return { shouldBeAnalysed: true };
  }
  return { shouldBeAnalysed: !globbed(uri, excludedGlobs()), reason: "Skipping analysis for the excluded file: " };
});

orior.server.on("sonarlint/filterOutExcludedFiles", ({ fileUris }) => ({
  fileUris: (fileUris ?? []).filter((uri) => !globbed(uri, excludedGlobs())),
}));

// A file of the tree, its name, its whole path and, where `read`, what it holds.
async function foundFile(path, read) {
  const name = path.split("/").pop();
  const content = read ? await orior.files.read(path).catch(() => null) : null;
  return { fileName: name, filePath: pathOfUri(uriInTree(path)), content };
}

orior.server.on("sonarlint/listFilesInFolder", async ({ folderUri }) => {
  sonar.folder ??= folderUri;
  const files = await orior.tree.files().catch(() => []);
  const wanted = files.filter((path) => {
    const name = path.split("/").pop();
    return name === SCANNER_PROPERTIES || name === AUTOSCAN_PROPERTIES || /^\.sonarlint\/[^/]+\.json$/.test(path);
  });
  const found = await Promise.all(wanted.map((path) => foundFile(path, true)));
  return { foundFiles: found };
});

// The files of the tree that a scan for hotspots analyzes, as the plugin passes them to the server. That is those that
// the server reads by the patterns that it gives, that git does not ignore, and that the settings do not exclude.
async function scannedFiles(patterns) {
  const files = await orior.tree.files().catch(() => []);
  const excluded = excludedGlobs();
  const read = files.filter((path) => {
    const uri = uriInTree(path);
    return globbed(uri, patterns) && !globbed(uri, excluded);
  });
  const ignored = await Promise.all(read.map((path) => orior.git.ignored(path).catch(() => false)));
  return read.filter((path, at) => !ignored[at]);
}

// The documents that a scan for hotspots passes the server: each file's text as the editor or the disk holds it. The
// scan leaves out a file past the largest size.
async function scannedDocuments(paths) {
  const texts = await Promise.all(
    paths.map((path) => (sonar.open.has(path) ? orior.editor.text(path) : orior.files.read(path)).catch(() => null)),
  );
  const documents = [];
  for (const [at, path] of paths.entries()) {
    const text = texts[at];
    if (text === null || text.length > SCAN_FILE_BYTES) {
      logged(`File will not be analysed because it's too large: ${path}`);
      continue;
    }
    documents.push({ uri: uriInTree(path), languageId: "[unknown]", version: 1, text });
  }
  return documents;
}
