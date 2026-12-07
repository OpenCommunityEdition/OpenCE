"""How far a joiner's MCC package download has got, as the host tells a dedicated server's events
(mcc_share_session.c's host_progress, mcc_share.c's mcc_share_host_progress): the package's bytes sent or already
held, in file order, said when the first go and at each tenth passed, compressed or not; the whole said once, on the
joiner's successful DONE, as "downloaded", and nothing on one given up."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure  # noqa: E402

CASES = ["tenths", "compressed", "held-resources", "done", "given-up", "events"]

SESSION = "port/linux/game/mcc_share_session.c"
SESSION_HEADER = "port/linux/game/mcc_share_session.h"
STAGE_HEADER = "port/linux/game/mcc_share_stage.h"

DEFINES = {
    SESSION_HEADER: ["MCC_SHARE_LEVEL_SIZE", "MCC_SHARE_CHUNK_BYTES", "MCC_SHARE_ZBLOCK_BYTES", "MCC_SHARE_ZWINDOW",
                     "MCC_SHARE_CODEC_ZLIB", "MCC_SHARE_ZFLAG_COMPRESSED", "MCC_SHARE_ZFLAG_FINAL",
                     "MCC_SHARE_WINDOW", "MCC_SHARE_HOST_TRANSFERS", "MCC_SHARE_HOST_MACHINES"],
    STAGE_HEADER: ["MCC_SHARE_STAGE_FILES", "MCC_SHARE_LEAF_SIZE"],
    "port/linux/game/mcc_share_list.h": ["MCC_SHARE_CREDIT_SIZE"],
    SESSION: ["MCC_SHARE_HOST_IDLE_TIMEOUT", "MCC_SHARE_ACTIVE_ADVANCED", "MCC_SHARE_OFFER_TIMEOUT"],
}

FUNCTIONS = ["share_elapsed", "share_now", "share_same", "share_level_text", "host_find", "host_free",
             "host_expired", "mcc_share_host_forget", "host_queue_pop", "host_package_bytes", "host_progress",
             "host_serve", "host_request_have", "mcc_share_host_request"]

# a fault in the code and the case that must catch it
NEGATIVE_CONTROLS = {
    "pieces-unsaid": (SESSION, ("        host_queue_pop(transfer);\n        host_progress(share,transfer,index,offset+length);",
                                "        host_queue_pop(transfer);"), "tenths"),
    "blocks-unsaid": (SESSION, ("                    host_queue_pop(transfer);\n"
                                "                    host_progress(share,transfer,index,offset+length);",
                                "                    host_queue_pop(transfer);"), "compressed"),
    "held-unsaid": (SESSION, ("    host_progress(share,transfer,transfer->request_file,0);", ""), "held-resources"),
    "every-piece-said": (SESSION, ("if (tenth<transfer->progress_said) return;", ""), "tenths"),
    "whole-said-sending": (SESSION, ("done>=total) return;", "done>total) return;"), "tenths"),
    "file-order-ignored": (SESSION, ("uint64_t done=host_package_bytes(transfer,file)+end;",
                                     "uint64_t done=end;"), "held-resources"),
    "done-unsaid": (SESSION, ("if (request.flags && share->env.host_progress) {", "if (0) {"), "done"),
    "given-up-said-whole": (SESSION, ("if (request.flags && share->env.host_progress) {",
                                      "if (share->env.host_progress) {"), "given-up"),
    "whole-not-downloaded": ("port/linux/game/mcc_share.c", ('done==total ? "downloaded"', 'done>total ? "downloaded"'),
                             "events"),
}


def define(source, name):
    """A #define's whole line."""
    match = re.search(r"^#define\s+" + re.escape(name) + r"\b.*$", source, re.M)
    if not match:
        raise LookupError(f"#define not found in the sources: {name}")
    return match.group(0)


def generated(fault=None):
    sources = {path: read(path) for path in (SESSION, SESSION_HEADER, STAGE_HEADER, "port/linux/game/mcc_share.c")}
    if fault:
        path, change, _ = fault
        sources[path] = mutated(sources[path], *change)
    header = sources[SESSION_HEADER]
    stage = sources[STAGE_HEADER]
    types = [define(read(path) if path not in sources else sources[path], name)
             for path, names in DEFINES.items() for name in names]
    types += [enum_with(header, "MCC_SHARE_OP_MANIFEST"), enum_with(header, "MCC_SHARE_RESULT_OK"),
              enum_with(stage, "MCC_SHARE_FILE_MAP"),
              structure(read("port/linux/src/sha256.h"), "sha256"),
              structure(stage, "mcc_share_file"), structure(stage, "mcc_share_io"),
              structure(header, "mcc_share_request"), structure(header, "mcc_share_response"),
              structure(header, "mcc_share_host_package"), structure(header, "mcc_share_env"),
              structure(header, "mcc_share_host_transfer")]
    code = [function(sources[SESSION], name) for name in FUNCTIONS]
    code.append(function(sources["port/linux/game/mcc_share.c"], "mcc_share_host_progress"))
    return (("types.inc", "\n\n".join(types) + "\n"), ("under_test.inc", "\n\n".join(code) + "\n"))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("mcc_share_progress", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault = NEGATIVE_CONTROLS[control]
    status, output = run(build("mcc_share_progress", generated(fault)), fault[2])
    assert status == CHECK_FAILED, f"the code with a fault ({control}) passed '{fault[2]}': the test cannot see it"
