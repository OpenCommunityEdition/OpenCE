"""Desktop preparation reads synthetic Xbox images without publishing or replacing maps."""

import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import ROOT, build, constant, function, read, run  # noqa: E402

SECTOR = 2048
TAG_CACHE_SIZE = constant(read("source/cache/physical_memory_map.h"), "TAG_CACHE_SIZE")


def executable():
    files = read("port/windows/src/win32_files.c" if os.name == "nt" else "port/linux/src/posix_files.c")
    helpers = [function(files, name) for name in ("split64", "posix_seek")]
    sources = [(name, read("port/linux/src/" + name)) for name in ("xiso.c", "xiso.h", "posix.h")]
    sources.extend([("platform.h", "#ifdef _WIN32\n#define O_CLOEXEC _O_NOINHERIT\n#endif\n"
                      "void platform_log(const char *format, ...);\n"),
                    ("under_test.inc", "\n".join(helpers))])
    return build("xiso", tuple(sources), ("xiso.c",))


def header(version=5, scenario=2, name=b"ui", length=SECTOR, offset=0, size=0):
    data = bytearray(SECTOR)
    struct.pack_into("<4sII", data, 0, b"daeh", version, length)
    struct.pack_into("<II", data, 0x10, offset, size)
    struct.pack_into("<32s", data, 0x20, name)
    struct.pack_into("<H", data, 0x60, scenario)
    data[-4:] = b"toof"
    return data


def image(files, folder=b"maps"):
    disc = bytearray(35 * SECTOR)
    descriptor = 32 * SECTOR
    for start in (descriptor, descriptor + 0x7EC):
        disc[start:start + 20] = b"MICROSOFT*XBOX*MEDIA"
    struct.pack_into("<II", disc, descriptor + 20, 33, SECTOR)
    struct.pack_into("<HHIIBB", disc, 33 * SECTOR, 0, 0, 34, SECTOR, 0x10, len(folder))
    disc[33 * SECTOR + 14:33 * SECTOR + 14 + len(folder)] = folder
    for index, (name, data) in enumerate(files):
        at = 34 * SECTOR + index * 64
        right = (index + 1) * 16 if index + 1 < len(files) else 0
        struct.pack_into("<HHIIBB", disc, at, 0, right, len(disc) // SECTOR, len(data), 0, len(name))
        disc[at + 14:at + 14 + len(name)] = name
        disc.extend(data)
        disc.extend(bytes(-len(data) % SECTOR))
    return disc


def with_picture():
    disc = image([(b"ui.map", header())])
    picture = struct.pack("<II", 320, 240) + b"\xff" * (320 * 240 // 15)
    root = 33 * SECTOR
    struct.pack_into("<H", disc, root + 2, 16)
    struct.pack_into("<HHIIBB11s", disc, root + 64, 0, 0, len(disc) // SECTOR, len(picture),
                     0, 11, b"default.xbe")
    return disc + picture


class DesktopImport(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.stage = self.root / "stage"
        self.source = self.root / "disc image.iso"

    def test_stage(self):
        files = [(b"UI.MaP", header()), (b"Another.map", header(scenario=0, name=b"another")), (b"loading.tga", b"picture"),
                 (b".opence-prepared", b"fake"), (b"../escape.map", header()), (b"extras.txt", b"other"),
                 (b"NuL.map", header()), (b"COM3 .foo.map", header())]
        self.source.write_bytes(image(files, b"maps_fr"))
        for name in ("maps", "maps.partial"):
            (self.root / name).mkdir()
            (self.root / name / "keep").write_bytes(b"mine")
        status, output = run(executable(), "stage", self.root)
        self.assertEqual(status, 0, output)
        self.assertEqual(output.splitlines(), ["2048/4103", "4096/4103", "4103/4103"])
        self.assertEqual({p.name: p.read_bytes() for p in self.stage.iterdir()},
                         {name.decode(): data for name, data in files[:3]})
        self.assertFalse((self.root / "escape.map").exists())
        for name in ("maps", "maps.partial"):
            self.assertEqual((self.root / name / "keep").read_bytes(), b"mine")

    def test_stage_conflict(self):
        self.source.write_bytes(image([(b"ui.map", header())]))
        self.stage.mkdir()
        existing = self.stage / "ui.map"
        existing.write_bytes(b"mine")
        self.assertEqual(run(executable(), "stage", self.root)[0], 3)
        self.assertEqual(existing.read_bytes(), b"mine")

    def test_file_appears_during_copy(self):
        self.source.write_bytes(image([(b"ui.map", header()), (b"next.map", header(scenario=0, name=b"next"))]))
        status, reason = run(executable(), "conflict", self.root)
        self.assertEqual(status, 3, reason)
        self.assertEqual((self.stage / "next.map").read_bytes(), b"mine")
        self.assertFalse((self.root / "maps").exists())

    def test_loading_picture_write_failure(self):
        self.source.write_bytes(with_picture())
        status, reason = run(executable(), "picture", self.root)
        self.assertEqual(status, 3, reason)
        self.assertIn("loading picture", reason)
        self.assertTrue((self.stage / "loading.tga").exists())

    def test_full_destination(self):
        self.source.write_bytes(image([(b"ui.map", header())]))
        status, reason = run(executable(), "full", self.root)
        self.assertEqual(status, 3)
        self.assertIn("free space", reason)
        self.assertFalse(self.stage.exists())

    def test_missing_source(self):
        self.assertEqual(run(executable(), "stage", self.root)[0], 3)
        self.assertFalse(self.stage.exists())

    def test_wrong_input(self):
        good = (b"ui.map", header())
        for disc, expected in (
            (b"not a disc", "Xbox disc image"),
            (image([good])[:-1], "complete"),
            (image([(b"a.map", header())]), "no ui.map"),
            (image([(b"ui.map", header(7))]), "ui.map"),
            (image([(b"ui.map", header(scenario=1))]), "ui.map"),
            (image([(b"ui.map", header()[:-1])]), "ui.map"),
            (image([(b"ui.map", header(name=b""))]), "ui.map"),
            (image([(b"ui.map", header(name=b"x" * 32))]), "ui.map"),
            (image([(b"ui.map", header(length=0x02300000))]), "ui.map"),
            (image([(b"ui.map", header(length=TAG_CACHE_SIZE + SECTOR, size=TAG_CACHE_SIZE + 1))]), "ui.map"),
            (image([(b"ui.map", header(offset=0xFFFFFFFF, size=1))]), "ui.map"),
            (image([(b"ui.map", header(offset=SECTOR, size=1))]), "ui.map"),
            (image([good, (b"solo.map", header(scenario=0, name=b"other"))]), "solo.map"),
            (image([good, (b"multi.map", header(scenario=3, name=b"multi"))]), "multi.map"),
            (image([good, (b"other.map", header(609))]), "other.map"),
        ):
            with self.subTest(expected=expected), tempfile.TemporaryDirectory() as folder:
                root = Path(folder)
                (root / self.source.name).write_bytes(disc)
                status, reason = run(executable(), "stage", root)
                self.assertEqual(status, 2, reason)
                self.assertIn(expected, reason)
                self.assertFalse((root / "maps").exists())

    def test_picker_rejects_a_bad_image(self):
        self.source.write_bytes(b"bad image")
        self.assertEqual(run(executable(), "picker", self.root)[0], 1)
        self.assertFalse((self.root / "maps").exists())

    def test_picker_keeps_its_own_rules(self):
        self.source.write_bytes(image([(b"ui.map", header(7)), (b"other.txt", b"other")]))
        status, output = run(executable(), "picker", self.root)
        self.assertEqual(status, 0, output)
        self.assertEqual((self.root / "maps" / "other.txt").read_bytes(), b"other")
        self.assertFalse((self.root / "maps.partial").exists())


GAME = ROOT / ("build/windows/OpenCE.exe" if os.name == "nt" else "build/linux/opence")


@unittest.skipUnless(GAME.is_file(), "needs a desktop build")
class LauncherPreparation(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.data = self.root / "Halo data \u65e5\u672c"
        self.data.mkdir()
        self.maps = self.data / "maps"
        self.receipt = self.maps / ".opence-prepared"
        self.config = self.root / "config.toml"
        self.source = self.root / "Halo \u00e9 \u65e5\u672c.xiso"
        self.game = "--game=" + str(self.source)
        self.source.write_bytes(image([(b"ui.map", header()), (b"solo.map", header(scenario=0, name=b"solo"))]))
        self.env = dict(os.environ, RECOMPLAUNCHER="1", RECOMPLAUNCHER_DATA=str(self.data),
                        HALO_CONFIG_FILE=str(self.config), SDL_VIDEODRIVER="dummy", HALO_HIDDEN_WINDOW="1")

    def prepare(self, *args, success=True):
        result = subprocess.run([str(GAME), "--prepare", *args], cwd=self.root, env=self.env,
                                capture_output=True, timeout=30)
        output = result.stdout.decode("utf-8")
        self.assertEqual(result.returncode == 0, success, (result.returncode, output, result.stderr))
        self.assertFalse(self.config.exists())
        self.assertFalse((self.root / "maps").exists())
        progress = [float(line.split()[1]) for line in output.splitlines() if line.startswith("progress ")]
        self.assertEqual(progress, sorted(progress))
        self.assertTrue(all(0 <= fraction <= 1 for fraction in progress))
        self.assertEqual(1 in progress, success)
        return output

    def test_packaged_library_move_and_reinstall(self):
        platform = "windows" if os.name == "nt" else "linux"
        packages = [ROOT / "dist" / f"halo-{platform}-{mode}" for mode in ("debug", "release")]
        if not all(folder.is_dir() for folder in packages):
            self.skipTest("needs both desktop packages")
        install = self.root / "Game"
        direct = self.root / "standalone"
        direct.mkdir()
        library = self.data
        shortcut = "halo.exe" if os.name == "nt" else "halo"
        env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("HALO_", "RECOMPLAUNCHER"))}
        env.update(HALO_DATA_ROOT=str(direct), HALO_SAVE_ROOT=str(direct / "saves"),
                   HALO_CONFIG_FILE=str(self.config), HALO_NET_ONLINE="0", HALO_SERVER_WEB_PORT="0",
                   SDL_VIDEODRIVER="dummy", HALO_HIDDEN_WINDOW="1")

        def launch(program, *args, managed=True, status=0):
            settings = dict(env, RECOMPLAUNCHER_DATA=str(library))
            if managed:
                settings["RECOMPLAUNCHER"] = "1"
            result = subprocess.run([install / program, *args], cwd=self.root, env=settings,
                                    capture_output=True, timeout=30)
            self.assertEqual(result.returncode, status, (program, result.stdout, result.stderr))
            return result.stdout + result.stderr

        # A missing rotation entry stops the dedicated server after it has
        # read the library's menu header and settings, before it opens a port.
        def check_server(program):
            output = launch(program, "--server", "--config", str(self.config), status=2)
            self.assertIn(b"data root ., saves ./saves, settings in ./", output)
            self.assertIn(b"library_missing", output)
            self.assertIn(b"for the rotation", output)

        shutil.copytree(packages[0], install)
        manifest = json.loads((install / "recomplauncher.json").read_text(encoding="utf-8"))
        game = next(name for name in manifest["start"]["program"] if (install / name).is_file())
        self.assertIn(b"no usable maps", launch(shortcut, "--server", managed=False, status=2))
        self.assertTrue((direct / "saves").is_dir())
        standalone = self.config.read_bytes()
        self.assertIn(b"recomp_achievements = true", standalone.splitlines())
        self.assertFalse(list(library.iterdir()))

        args = [arg.replace("{input:game}", str(self.source)) for arg in manifest["prepare"]["args"]]
        launch(game, *args)
        receipt = self.receipt.read_bytes()
        self.source.unlink()
        config = library / "config.toml"
        config.write_text("[server]\nrotation = 'library_missing:slayer'\n[display]\nvsync = false\n"
                          "[game]\nrecomp_achievements = false\n")
        check_server(shortcut)
        settings = config.read_bytes()
        self.assertIn(b"vsync = false", settings.splitlines())
        self.assertIn(b"recomp_achievements = false", settings.splitlines())
        profile = Path("saves/u/UDATA/player/savegame.bin")
        (library / profile).parent.mkdir(parents=True, exist_ok=True)
        (library / profile).write_bytes(b"player checkpoint")
        library = library.rename(self.root / "Moved \u65e5\u672c")
        for package in reversed(packages):
            with self.subTest(package=package.name):
                shutil.rmtree(install)
                shutil.copytree(package, install)
                self.assertIn(b"Already built", launch(shortcut, "--prepare"))
                check_server(game)
                self.assertFalse(self.data.exists())
                self.assertEqual((library / "maps/.opence-prepared").read_bytes(), receipt)
                self.assertEqual((library / "config.toml").read_bytes(), settings)
                self.assertEqual((library / profile).read_bytes(), b"player checkpoint")
                self.assertFalse((install / "config.toml").exists())
                self.assertEqual(self.config.read_bytes(), standalone)
        self.assertIn(b"no usable maps", launch(game, "--server", managed=False, status=2))
        self.assertEqual((library / "config.toml").read_bytes(), settings)

    def test_server_without_maps_uses_only_the_selected_library(self):
        other = self.root / "standalone"
        other.mkdir()
        self.config.write_text("[paths]\nsaves = 'standalone'\n")
        self.env.update(HALO_DATA_ROOT=str(other), HALO_SAVE_ROOT=str(other), HALO_LOG_ROOT=str(other),
                        HALO_SERVER_WEB_PORT="0", HALO_NET_ONLINE="0")
        maps = self.data / "custom_maps" / "collection"
        maps.mkdir(parents=True)
        (maps / "example.map").hardlink_to(self.source)
        for folder in (self.data, self.root / "another library", self.data):
            folder.mkdir(exist_ok=True)
            self.env["RECOMPLAUNCHER_DATA"] = str(folder)
            settings = folder / "config.toml"
            settings.write_text("[paths]\nsaves = 'previous'\n[update]\nauto = true\n")
            result = subprocess.run([str(GAME), "--server", "--config", str(self.config)], cwd=self.root,
                                    env=self.env, capture_output=True, timeout=30)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(b"data root ., saves ./saves, settings in ./", result.stdout, result.stderr)
            self.assertTrue((folder / "saves").is_dir())
            self.assertIn("saves = 'previous'", settings.read_text())
            self.assertIn("recomp_achievements = true", settings.read_text().splitlines())
            self.assertFalse((folder / "previous").exists())
            self.assertEqual(list(other.iterdir()), [])
            self.assertEqual(self.config.read_text(), "[paths]\nsaves = 'standalone'\n")

    def test_game_rejects_invalid_data_before_reading_settings(self):
        for root in ("", "relative", str(self.root / "missing")):
            self.env["RECOMPLAUNCHER_DATA"] = root
            result = subprocess.run([str(GAME), "--server"], cwd=self.root, env=self.env,
                                    capture_output=True, timeout=30)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(b"RecompLauncher", result.stderr)
            self.assertFalse(self.config.exists())

    def test_game_refuses_a_link_to_standalone_settings(self):
        self.config.write_text("[paths]\nsaves = 'standalone'\n")
        (self.data / "config.toml").hardlink_to(self.config)
        result = subprocess.run([str(GAME), "--server"], cwd=self.root, env=self.env,
                                capture_output=True, timeout=30)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b"RecompLauncher", result.stderr)
        self.assertEqual(self.config.read_text(), "[paths]\nsaves = 'standalone'\n")
        self.assertFalse((self.data / "saves").exists())

    def test_game_refuses_links_in_writable_folders(self):
        backup = self.root / "backup.bin"
        backup.write_bytes(b"previous game")
        for path in ("saves/u/UDATA/player/savegame.bin", "logs/DEBUG.TXT", "cache/cache000.map",
                     "custom_maps/downloaded_maps.txt", "custom_maps/test.map.part", "mods/load_order.toml.new"):
            with self.subTest(path=path):
                link = self.data / path
                link.parent.mkdir(parents=True, exist_ok=True)
                link.hardlink_to(backup)
                result = subprocess.run([str(GAME), "--server"], cwd=self.root, env=self.env,
                                        capture_output=True, timeout=30)
                link.unlink()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(b"RecompLauncher", result.stderr)
                self.assertFalse((self.data / "config.toml").exists())
                self.assertEqual(backup.read_bytes(), b"previous game")

    def test_managed_server_creates_only_the_library_publisher_key(self):
        self.env.pop("HALO_SERVER_PUBLISHER_KEY", None)
        for name in ("../outside.key", "other.key", "publisher.key"):
            self.env["HALO_SERVER_PUBLISHER_KEY_FILE"] = name
            result = subprocess.run([str(GAME), "--server", "--keygen"], cwd=self.root, env=self.env,
                                    capture_output=True, timeout=30)
            self.assertEqual(result.returncode == 0, name == "publisher.key", result.stderr)
            self.assertFalse((self.root / "outside.key").exists())
            self.assertFalse((self.data / "other.key").exists())
        self.assertTrue((self.data / "publisher.key").is_file())

    def test_non_launcher_marker_leaves_paths_alone(self):
        self.env.update(RECOMPLAUNCHER="0", HALO_DATA_ROOT=str(self.root), HALO_SAVE_ROOT=str(self.root / "direct"))
        result = subprocess.run([str(GAME), "--server"], cwd=self.root, env=self.env,
                                capture_output=True, timeout=30)
        self.assertNotEqual(result.returncode, 0)
        self.assertTrue(self.config.is_file())
        self.assertTrue((self.root / "direct").is_dir())
        self.assertEqual(list(self.data.iterdir()), [])

    def test_generated_loading_picture(self):
        self.source.write_bytes(with_picture())
        self.prepare(self.game)
        picture = (self.maps / "loading.tga").read_bytes()
        self.assertEqual(picture[18:], b"\xf0" * (320 * 240 * 3))
        self.assertIn("Already built", self.prepare())

    def test_conflicting_commands(self):
        for args in (("--version",), ("--server",), ("--game=",), (self.game, self.game), ("--prepare",)):
            with self.subTest(args=args):
                self.prepare(*args, success=False)
        self.assertEqual(list(self.data.iterdir()), [])

    def test_invalid_destination(self):
        for root in ("", "relative", str(self.root / "missing"), str(self.root / ".." / self.root.name)):
            self.env["RECOMPLAUNCHER_DATA"] = root
            self.prepare(self.game, success=False)
        self.env["RECOMPLAUNCHER_DATA"] = str(self.data)
        self.env.pop("RECOMPLAUNCHER")
        self.prepare(self.game, success=False)
        self.assertEqual(list(self.data.iterdir()), [])

    def test_update_and_replacement(self):
        self.prepare(self.game)
        original = self.receipt.read_bytes()
        self.assertNotIn(str(self.source).encode(), original)
        self.assertIn("progress 1 Already built", self.prepare(self.game))
        self.source.unlink()
        self.assertIn("progress 1 Already built", self.prepare())
        self.source.write_bytes(image([(b"ui.map", header(7))]))
        self.assertIn("wrong-input game ", self.prepare(self.game, success=False))
        self.assertEqual(self.receipt.read_bytes(), original)
        changed = header(scenario=0, name=b"solo")
        changed[200] = 1
        self.source.write_bytes(image([(b"ui.map", header()), (b"solo.map", changed)]))
        self.prepare(self.game)
        self.assertEqual((self.maps / "solo.map").read_bytes(), changed)
        self.assertNotEqual(self.receipt.read_bytes(), original)

    def test_bad_cache_header_keeps_the_previous_install(self):
        self.prepare(self.game)
        original = {p.name: p.read_bytes() for p in self.maps.iterdir()}
        for menu in (header(name=b"other"), header(offset=SECTOR, size=1)):
            self.source.write_bytes(image([(b"ui.map", menu)]))
            self.assertIn("wrong-input game ", self.prepare(self.game, success=False))
            self.assertEqual({p.name: p.read_bytes() for p in self.maps.iterdir()}, original)

    def test_preserves_unowned_maps(self):
        self.maps.mkdir()
        other = self.maps / "ui.map"
        other.write_bytes(b"mine")
        self.prepare(self.game, success=False)
        self.assertEqual(other.read_bytes(), b"mine")
        self.assertFalse(self.receipt.exists())

    def test_rejects_incomplete_or_changed_copy(self):
        self.prepare(self.game)
        ui = self.maps / "ui.map"
        changed = header()
        changed[123] = 5
        ui.write_bytes(changed)
        self.prepare(success=False)
        self.prepare(self.game, success=False)
        self.assertEqual(ui.read_bytes(), changed)
        ui.unlink()
        self.prepare(success=False)

    def test_unexpected_file_prevents_replacement(self):
        self.prepare(self.game)
        other = self.maps / "my map.map"
        other.write_bytes(b"mine")
        self.source.write_bytes(image([(b"ui.map", header())]))
        self.prepare(self.game, success=False)
        self.assertEqual(other.read_bytes(), b"mine")

    def test_game_lock(self):
        with (self.data / ".opence.lock").open("ab") as lock:
            if os.name != "nt":
                import fcntl
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            self.prepare(self.game, success=False)
            self.assertFalse(self.maps.exists())
        self.prepare(self.game)

    def test_unowned_stage(self):
        stage = self.data / ".opence-staging"
        stage.mkdir()
        other = stage / "ui.map"
        other.write_bytes(b"mine")
        self.prepare(self.game, success=False)
        self.assertEqual(other.read_bytes(), b"mine")

    def large_image(self):
        disc = image([(b"ui.map", header())])
        large = 32 * 1024 * 1024
        struct.pack_into("<I", disc, 34 * SECTOR + 8, large)
        with self.source.open("wb") as source:
            source.write(disc)
            source.truncate(35 * SECTOR + large)
        return large

    def cancel_copy(self):
        large = self.large_image()
        with subprocess.Popen([str(GAME), "--prepare", self.game], cwd=self.root, env=self.env,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE) as process:
            try:
                for line in process.stdout:
                    if b"Copying Xbox maps" in line:
                        break
                else:
                    self.fail("copy never started")
            finally:
                process.kill()
                process.wait(timeout=10)
        self.assertFalse(self.maps.exists())
        return large

    def test_cancel_during_copy(self):
        large = self.cancel_copy()
        self.prepare(self.game)
        self.assertEqual((self.maps / "ui.map").stat().st_size, large)
        self.assertFalse((self.data / ".opence-staging").exists())

    def test_edited_partial_copy(self):
        self.cancel_copy()
        partial = self.data / ".opence-staging" / "ui.map"
        partial.write_bytes(b"mine")
        self.prepare(self.game, success=False)
        self.assertEqual(partial.read_bytes(), b"mine")

    def test_replaced_partial_copy(self):
        self.cancel_copy()
        partial = self.data / ".opence-staging" / "ui.map"
        partial.rename(self.root / "old")
        partial.write_bytes(b"mine")
        self.prepare(self.game, success=False)
        self.assertEqual(partial.read_bytes(), b"mine")

    def test_linked_destination(self):
        link = self.root / "linked"
        if os.name == "nt":
            import _winapi
            _winapi.CreateJunction(str(self.data), str(link))
            self.addCleanup(link.rmdir)
        else:
            link.symlink_to(self.data, target_is_directory=True)
        self.env["RECOMPLAUNCHER_DATA"] = str(link)
        self.prepare(self.game, success=False)
        self.assertFalse(self.maps.exists())

    def test_missing_image(self):
        self.source.unlink()
        output = self.prepare(self.game, success=False)
        self.assertNotIn("wrong-input", output)
        self.assertFalse(self.maps.exists())
        self.assertIn("wrong-input game ", self.prepare(success=False))

    def test_interrupted_first_install(self):
        self.prepare(self.game)
        self.maps.rename(self.data / ".opence-staging")
        self.prepare()
        self.assertTrue(self.receipt.is_file())

    def test_conflicting_first_install(self):
        self.prepare(self.game)
        copy = self.data / ".opence-staging"
        self.maps.rename(copy)
        self.maps.mkdir()
        (self.maps / "ui.map").write_bytes(b"mine")
        for name in (".opence-staging", ".opence-previous"):
            with self.subTest(folder=name):
                if copy.name != name:
                    copy = copy.rename(self.data / name)
                self.prepare(success=False)
                self.assertTrue((copy / ".opence-prepared").is_file())
                self.assertEqual((self.maps / "ui.map").read_bytes(), b"mine")

    def test_long_conflict_before_prepare(self):
        result = subprocess.run([str(GAME), "x" * 4096, "--prepare"], cwd=self.root, env=self.env,
                                capture_output=True, timeout=30)
        self.assertNotEqual(result.returncode, 0)
        self.assertFalse(self.config.exists())

    def test_setup_logs(self):
        result = subprocess.run([str(GAME), "--prepare", self.game], cwd=self.root, env=self.env,
                                capture_output=True, timeout=30)
        self.assertEqual(result.returncode, 0)
        self.assertNotIn(b"solo.map", result.stderr + result.stdout)

    def edit_during_prepare(self, message, path, data=b"changed", keep_time=False):
        with subprocess.Popen([str(GAME), "--prepare", self.game], cwd=self.root, env=self.env,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE) as process:
            try:
                for line in process.stdout:
                    if message in line:
                        if keep_time:
                            before = path.stat()
                        with path.open("r+b") as output:
                            output.write(data)
                        if keep_time:
                            os.utime(path, ns=(before.st_atime_ns, before.st_mtime_ns))
                        break
                else:
                    self.fail("setup did not reach " + message.decode())
                self.assertNotEqual(process.wait(timeout=30), 0)
            finally:
                if process.poll() is None:
                    process.kill()

    def check_changed_replacement(self, name, data):
        large = self.large_image()
        self.prepare(self.game)
        original = self.receipt.read_bytes()
        self.source.write_bytes(image([(b"ui.map", header())]))
        # A quick edit on Windows can leave both the size and the write time unchanged.
        stage = self.data / ".opence-staging" / name
        self.edit_during_prepare(b"Installing Xbox maps", stage, data, keep_time=True)
        self.assertEqual((self.maps / "ui.map").stat().st_size, large)
        self.assertEqual(self.receipt.read_bytes(), original)
        self.assertEqual(stage.read_bytes()[:len(data)], data)

    def test_changed_stage_during_replacement(self):
        self.check_changed_replacement("ui.map", b"changed")

    def test_changed_image_digest_during_replacement(self):
        self.check_changed_replacement(".opence-prepared", b"OpenCE maps 1 " + b"0" * 64)

    def test_changed_maps_during_reuse(self):
        self.large_image()
        self.prepare(self.game)
        self.edit_during_prepare(b"Checking the disc image", self.maps / "ui.map")
        self.assertEqual((self.maps / "ui.map").read_bytes()[:7], b"changed")

    def test_changed_source_during_reuse(self):
        self.large_image()
        self.prepare(self.game)
        self.edit_during_prepare(b"Checking the disc image", self.source)
        self.assertTrue(self.receipt.is_file())

    def test_interrupted_publish(self):
        self.prepare(self.game)
        self.maps.rename(self.data / ".opence-previous")
        self.prepare()
        self.assertTrue(self.receipt.is_file())
        self.assertFalse((self.data / ".opence-previous").exists())
