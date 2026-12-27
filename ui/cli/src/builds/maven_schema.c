// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// maven_schema.c: what a POM's elements may contain, and the words that its values take. That is the children that each
// element may contain. An element inside a `configuration` or a `properties` is its plugin's or its reader's, and the
// call does not check it. Also the scopes that a dependency takes, and the phases of Maven's lifecycles
#include "maven_internal.h"

// the children each element may contain, its name first and an EMBED_NULL after the last child
static const char *const s_schema[][31] = {
    {"project",
     "modelVersion",
     "parent",
     "groupId",
     "artifactId",
     "version",
     "packaging",
     "name",
     "description",
     "url",
     "inceptionYear",
     "organization",
     "licenses",
     "developers",
     "contributors",
     "mailingLists",
     "prerequisites",
     "modules",
     "scm",
     "issueManagement",
     "ciManagement",
     "distributionManagement",
     "properties",
     "dependencyManagement",
     "dependencies",
     "repositories",
     "pluginRepositories",
     "build",
     "reporting",
     "profiles",
     EMBED_NULL},
    {"parent", "groupId", "artifactId", "version", "relativePath", EMBED_NULL},
    {"organization", "name", "url", EMBED_NULL},
    {"licenses", "license", EMBED_NULL},
    {"license", "name", "url", "distribution", "comments", EMBED_NULL},
    {"developers", "developer", EMBED_NULL},
    {"contributors", "contributor", EMBED_NULL},
    {"developer", "id", "name", "email", "url", "organization", "organizationUrl", "roles", "timezone", "properties",
     EMBED_NULL},
    {"contributor", "name", "email", "url", "organization", "organizationUrl", "roles", "timezone", "properties",
     EMBED_NULL},
    {"roles", "role", EMBED_NULL},
    {"mailingLists", "mailingList", EMBED_NULL},
    {"mailingList", "name", "subscribe", "unsubscribe", "post", "archive", "otherArchives", EMBED_NULL},
    {"otherArchives", "otherArchive", EMBED_NULL},
    {"prerequisites", "maven", EMBED_NULL},
    {"modules", "module", EMBED_NULL},
    {"scm", "connection", "developerConnection", "tag", "url", EMBED_NULL},
    {"issueManagement", "system", "url", EMBED_NULL},
    {"ciManagement", "system", "url", "notifiers", EMBED_NULL},
    {"notifiers", "notifier", EMBED_NULL},
    {"notifier", "type", "sendOnError", "sendOnFailure", "sendOnSuccess", "sendOnWarning", "address", "configuration",
     EMBED_NULL},
    {"distributionManagement", "repository", "snapshotRepository", "site", "downloadUrl", "relocation", "status",
     EMBED_NULL},
    {"repository", "uniqueVersion", "releases", "snapshots", "id", "name", "url", "layout", EMBED_NULL},
    {"snapshotRepository", "uniqueVersion", "releases", "snapshots", "id", "name", "url", "layout", EMBED_NULL},
    {"site", "id", "name", "url", EMBED_NULL},
    {"relocation", "groupId", "artifactId", "version", "message", EMBED_NULL},
    {"dependencyManagement", "dependencies", EMBED_NULL},
    {"dependencies", "dependency", EMBED_NULL},
    {"dependency", "groupId", "artifactId", "version", "type", "classifier", "scope", "systemPath", "exclusions",
     "optional", EMBED_NULL},
    {"exclusions", "exclusion", EMBED_NULL},
    {"exclusion", "groupId", "artifactId", EMBED_NULL},
    {"repositories", "repository", EMBED_NULL},
    {"pluginRepositories", "pluginRepository", EMBED_NULL},
    {"pluginRepository", "releases", "snapshots", "id", "name", "url", "layout", EMBED_NULL},
    {"releases", "enabled", "updatePolicy", "checksumPolicy", EMBED_NULL},
    {"snapshots", "enabled", "updatePolicy", "checksumPolicy", EMBED_NULL},
    {"build", "sourceDirectory", "scriptSourceDirectory", "testSourceDirectory", "outputDirectory",
     "testOutputDirectory", "extensions", "defaultGoal", "resources", "testResources", "directory", "finalName",
     "filters", "pluginManagement", "plugins", EMBED_NULL},
    {"extensions", "extension", EMBED_NULL},
    {"extension", "groupId", "artifactId", "version", EMBED_NULL},
    {"resources", "resource", EMBED_NULL},
    {"testResources", "testResource", EMBED_NULL},
    {"resource", "targetPath", "filtering", "directory", "includes", "excludes", EMBED_NULL},
    {"testResource", "targetPath", "filtering", "directory", "includes", "excludes", EMBED_NULL},
    {"includes", "include", EMBED_NULL},
    {"excludes", "exclude", EMBED_NULL},
    {"filters", "filter", EMBED_NULL},
    {"pluginManagement", "plugins", EMBED_NULL},
    {"plugins", "plugin", EMBED_NULL},
    {"plugin", "groupId", "artifactId", "version", "extensions", "executions", "dependencies", "inherited",
     "configuration", "reportSets", EMBED_NULL},
    {"executions", "execution", EMBED_NULL},
    {"execution", "id", "phase", "goals", "inherited", "configuration", EMBED_NULL},
    {"goals", "goal", EMBED_NULL},
    {"reporting", "excludeDefaults", "outputDirectory", "plugins", EMBED_NULL},
    {"reportSets", "reportSet", EMBED_NULL},
    {"reportSet", "id", "reports", "inherited", "configuration", EMBED_NULL},
    {"reports", "report", EMBED_NULL},
    {"profiles", "profile", EMBED_NULL},
    {"profile", "id", "activation", "build", "modules", "distributionManagement", "properties", "dependencyManagement",
     "dependencies", "repositories", "pluginRepositories", "reporting", EMBED_NULL},
    {"activation", "activeByDefault", "jdk", "os", "property", "file", "packaging", EMBED_NULL},
    {"os", "name", "family", "arch", "version", EMBED_NULL},
    {"property", "name", "value", EMBED_NULL},
    {"file", "missing", "exists", EMBED_NULL}};

const char *const *cli_maven_schema(const CliMavenSizeNameCtx *args)
{
    unsigned int *count = args->count_pointer;
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_schema) / EMBED_SIZEOF(s_schema[0]); at += 1u)
    {
        if ((cellul.len(&(CatenaFinitaCfg){.src = s_schema[at][0], .cap = POOL_BYTES}) == args->size) &&
            (memor.cmp(&(MemoriaCfg){.src = s_schema[at][0], .other = args->name, .bytes = (embed_word)args->size}) ==
             0))
        {
            unsigned int children = 0u;
            while ((children < 30u) && (s_schema[at][children + 1u] != EMBED_NULL))
            {
                children += 1u;
            }
            *count = children;
            return &s_schema[at][1];
        }
    }
    *count = 0u;
    return EMBED_NULL;
}
