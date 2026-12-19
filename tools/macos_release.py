"""Match a completed Build to its published release before building or uploading the Mac ZIP."""

import sys

from .release import github, pr_version


def release_version(number, commit):
    tag = f"build-{number}"
    release = github(f"releases/tags/{tag}")
    if release["draft"] or release["prerelease"] or release["tag_name"] != tag:
        raise ValueError(f"Expected a published release for {tag}")
    # A newer release may have appeared while the Mac was in the queue.
    if release["target_commitish"] != commit or github(f"git/ref/tags/{tag}")["object"]["sha"] != commit:
        raise ValueError(f"{tag} does not match the Build commit {commit}")
    return pr_version(release["name"])


if __name__ == "__main__":
    number, commit = sys.argv[1:]
    version = release_version(number, commit)
    print(f"HALO_BUILD_NUMBER={number}")
    print(f"HALO_BUILD_VERSION={version}")
