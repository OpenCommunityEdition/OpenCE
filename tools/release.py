"""Resolve a main build's version and changelog before any platform builds."""

import json
import os
from pathlib import Path
import re
import subprocess


VERSION = r"(0|[1-9][0-9]{0,4})\.(0|[1-9][0-9]{0,4})\.(0|[1-9][0-9]{0,4})([a-z]?)"


def version_key(version):
    # Windows VERSIONINFO has three 16-bit components and a build number.
    match = re.fullmatch(VERSION, version)
    if not match or max(map(int, match.groups()[:3])) > 65535:
        raise ValueError("Expected a version like 1.0.9 or 1.0.9a")
    return int(match[1]), int(match[2]), int(match[3]), match[4]


def pr_version(title):
    match = re.fullmatch(r"OpenCE (\S+)(?: (?:release|hotfix))?", title)
    if not match:
        raise ValueError("Name the release PR 'OpenCE 1.0.9' or 'OpenCE 1.0.9a', for example")
    version_key(match[1])
    return match[1]


def merged_pr(pulls, sha):
    matches = [pr for pr in pulls if pr["merged_at"] and pr["base"]["ref"] == "main"
               and pr["merge_commit_sha"] == sha]
    if len(matches) != 1:
        raise ValueError("Expected one merged release PR for this main commit")
    return matches[0]


def changelog(body, version):
    text = (body or "").replace("\r\n", "\n").strip()
    heading = re.search(r"^#{1,6} +(?:OpenCE +(\S+) +)?Changelog[ \t]*$", text, re.M | re.I)
    if heading:
        if heading[1] and heading[1] != version:
            raise ValueError("Changelog heading and release version disagree")
        text = text[heading.end():].strip()
    if not text:
        raise ValueError("Include a changelog in the release PR description")
    return text


def check_version(version, releases):
    current = version_key(version)
    for item in releases:
        name = item["name"] or ""
        if item.get("draft") or item.get("prerelease"):
            continue
        if re.fullmatch("OpenCE " + VERSION, name) and current <= version_key(name.split()[1]):
            raise ValueError(f"OpenCE {version} must be newer than {name}")


def github(path):
    return json.loads(subprocess.check_output(["gh", "api", "repos/{owner}/{repo}/" + path]))


def release_notes(changes):
    limits = Path("port/linux/include/halo_port_limits.h").read_text(encoding="utf-8")
    network = re.search(r"^#define HALO_PORT_NETWORK_VERSION ([0-9]+)$", limits, re.M)
    if not network:
        raise ValueError("Missing network version for dedicated server updates")
    repo = os.environ["GITHUB_SERVER_URL"] + "/" + os.environ["GITHUB_REPOSITORY"]
    # Older dedicated servers read the first "Network version:" in the notes.
    return (f"Network version: {network[1]}  \n"
            f"[Build {os.environ['GITHUB_RUN_NUMBER']}]({repo}/actions/runs/{os.environ['GITHUB_RUN_ID']})"
            f" · [Commit]({repo}/commit/{os.environ['GITHUB_SHA']})\n\n"
            f"{changes}\n\n---\n\nThe release builds are for playing. "
            "Debug builds stop at the first failed assertion and log it.\n")


def main():
    event = json.loads(Path(os.environ["GITHUB_EVENT_PATH"]).read_text(encoding="utf-8"))
    kind = os.environ["GITHUB_EVENT_NAME"]
    inputs = event.get("inputs", {})
    if kind == "workflow_dispatch" and (inputs.get("version") or inputs.get("changelog")):
        version = inputs.get("version", "")
        body = inputs.get("changelog")
    else:
        if kind == "pull_request":
            pr = event["pull_request"]
        else:
            sha = os.environ["GITHUB_SHA"]
            pr = merged_pr(github(f"commits/{sha}/pulls"), sha)
        version = pr_version(pr["title"])
        body = pr["body"]
    check_version(version, github("releases?per_page=100"))
    changes = changelog(body, version)
    if kind != "pull_request":
        Path("notes.md").write_text(release_notes(changes), encoding="utf-8")
    with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
        print(f"version={version}", file=output)
    print(f"OpenCE {version}")


if __name__ == "__main__":
    main()
