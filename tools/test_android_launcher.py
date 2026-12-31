"""Run Android's launch and update decisions against small substitutes for the Android UI."""

import subprocess
import tempfile
from pathlib import Path
from shutil import which
from unittest import skipUnless
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
JAVA = ROOT / "port/android/app/src/main/java/com/halo/decomp"


def method(owner, declaration):
    source = (JAVA / (owner + ".java")).read_text(encoding="utf-8")
    start = source.index("    " + declaration)
    return source[start:source.index("\n    }", start) + 6]


@skipUnless(which("javac") and which("java"), "needs JDK 17+")
def test_launch():
    launcher = method("LauncherActivity", "private void startGame(")
    lifecycle = "".join(method("LauncherActivity", signature) for signature in (
        "protected void onCreate(", "protected void onNewIntent(", "protected void onSaveInstanceState(",
        "protected void onResume(", "private void showImport(", "protected void onDestroy(", "private static void finishImport("))
    lifecycle += method("LauncherActivity", "private String takeSession(")
    lifecycle += method("LauncherActivity", "public Object onRetainNonConfigurationInstance(")
    installed = method("UpdateReceiver", "private boolean installedByLauncher(")
    replaced = method("UpdateReceiver", "public void onReceive(")
    running = method("HaloActivity", "protected void onNewIntent(")
    running += method("HaloActivity", "private void changeSession(")
    updates = method("HaloActivity", "private void startUpdates(")
    stop = method("Updater", "void stop(")
    install = method("Updater", "private void install(")
    code = """
import java.io.File;
class LaunchTest {
    static class Bundle {
        boolean value;
        void putBoolean(String name, boolean saved) { value = saved; }
        boolean getBoolean(String name) { return value; }
    }
    static class View {
        static final int VISIBLE = 1, GONE = 0;
        boolean enabled = true;
        void setEnabled(boolean value) { enabled = value; }
        boolean isEnabled() { return enabled; }
        void setVisibility(int value) {}
        void setText(String value) {}
        void requestFocus() {}
    }
    static class Handler { void post(Runnable work) { work.run(); } }
    static class Build { static class VERSION { static int SDK_INT; } }
    static class PackageManager {
        static class NameNotFoundException extends Exception {}
        String issuer;
        PackageManager getInstallSourceInfo(String name) throws NameNotFoundException { return this; }
        String getInitiatingPackageName() { return issuer; }
        String getInstallerPackageName(String name) { return issuer; }
    }
    static class Context extends Activity {
        PackageManager packages = new PackageManager();
        File getCacheDir() { return new File(System.getProperty("java.io.tmpdir")); }
        String getPackageName() { return "com.halo.decomp"; }
        PackageManager getPackageManager() { return packages; }
    }
    static class Receiver {
""" + installed + replaced + """
    }
    static class Log {
        static int warnings;
        static void i(String tag, String text) {}
        static void w(String tag, String text) {
            assert text.equals("RecompLauncher sent an invalid achievement session");
            warnings++;
        }
    }
    static class Intent {
        static final String ACTION_MAIN = "main", ACTION_VIEW = "view", ACTION_MY_PACKAGE_REPLACED = "upgraded";
        static final int FLAG_GRANT_READ_URI_PERMISSION = 1, FLAG_ACTIVITY_NEW_TASK = 2;
        java.util.Map<String, String> extras = new java.util.HashMap<>();
        String action;
        Intent(Object owner, Class<?> target) {}
        Intent(String action) { this.action = action; }
        void setAction(String value) { action = value; }
        void removeExtra(String name) { extras.remove(name); }
        String getAction() { return action; }
        String getStringExtra(String name) { return extras.get(name); }
        void putExtra(String name, String value) { extras.put(name, value); }
        void setDataAndType(String uri, String type) {}
        void addFlags(int flags) {}
    }
    static class Uri { static String parse(String s) { return s; } }
    static class UpdateProvider { static final String AUTHORITY = "app", DIRECTORY = "update", APK = "game.apk"; }
    static class Activity {
        Intent intent, started;
        Object retained;
        Object getLastNonConfigurationInstance() { return retained; }
        boolean finished;
        void startActivity(Intent game) { started = game; }
        void setIntent(Intent value) { intent = value; }
        Intent getIntent() { return intent; }
        void finish() { finished = true; }
        boolean isFinishing() { return finished; }
        boolean isDestroyed() { return false; }
        protected void onNewIntent(Intent value) {}
        protected void onCreate(Bundle state) {}
        protected void onSaveInstanceState(Bundle state) {}
        protected void onResume() {}
        protected void onDestroy() {}
        File getExternalFilesDir(Object name) { return null; }
    }
    static class LauncherActivity extends Activity {
        static LauncherActivity importScreen;
        static Handler handler = new Handler();
        static boolean importing;
        File dataRoot;
        View pick = new View(), progress = new View(), status = new View();
        int invites;
        boolean managed, data;
        String session;
        boolean haveData() { return data; }
        void passOnHardwareId() {}
        void buildInterface() {}
        void passOnInvite(Intent value) { if (Intent.ACTION_VIEW.equals(value.getAction())) invites++; }
""" + launcher + lifecycle + """
    }
    static class Dialog { boolean dismissed; void dismiss() { dismissed = true; } }
    static class Updater {
        boolean started, stopped;
        Dialog dialog;
        void start(Activity activity) { started = true; }
""" + stop + install + """
    }
    static class HaloActivity extends Activity {
        final Updater updater = new Updater();
        static String current;
        static void setRecompSession(String value) { current = value; }
        boolean managed;
""" + running + updates + """
    }
    public static void main(String[] args) throws Exception {
        for (int api : new int[] {28, 30, 35}) {
            Build.VERSION.SDK_INT = api;
            Intent upgrade = new Intent(Intent.ACTION_MY_PACKAGE_REPLACED);
            Context device = new Context();
            Receiver receiver = new Receiver();
            device.packages.issuer = "com.recomplauncher.app";
            receiver.onReceive(device, upgrade);
            assert device.started == null;
            device.packages.issuer = "com.halo.decomp";
            receiver.onReceive(device, upgrade);
            assert device.started != null;
        }
        Intent ordinary = new Intent("main"), launch = new Intent("main"), invite = new Intent("view");
        launch.putExtra("RECOMPLAUNCHER", "1");
        launch.putExtra("unrelated", "ignored");
        LauncherActivity direct = new LauncherActivity();
        direct.setIntent(launch);
        direct.data = true;
        direct.onCreate(null);
        assert direct.started.extras.equals(java.util.Map.of("RECOMPLAUNCHER", "1"));
        String session = "tcp:4000:one-key";
        HaloActivity playing = new HaloActivity();
        for (String value : new String[] {"tcp:0:key", "tcp:65536:key", "tcp:1:", "tcp:1:key\\n", "file:123:key",
                                          "tcp:80:bad:key", "tcp:999:" + "A".repeat(256), session}) {
            int before = Log.warnings;
            launch.putExtra("RL_SESSION", value);
            LauncherActivity open = new LauncherActivity();
            open.data = true;
            open.setIntent(launch);
            open.onCreate(null);
            assert launch.getStringExtra("RL_SESSION") == null;
            assert Log.warnings == before + (session.equals(value) ? 0 : 1);
            playing.changeSession(open.started);
            assert open.started.getStringExtra("RL_SESSION") == null;
            assert session.equals(value) ? session.equals(HaloActivity.current) : HaloActivity.current == null;
        }
        playing.onNewIntent(invite);
        assert session.equals(HaloActivity.current);
        playing.onNewIntent(ordinary);
        assert HaloActivity.current == null;
        launch.putExtra("RL_SESSION", session);
        LauncherActivity picker = new LauncherActivity();
        picker.setIntent(ordinary);
        picker.onCreate(null);
        picker.onNewIntent(launch);
        picker.onNewIntent(invite);
        LauncherActivity.importing = true;
        picker.showImport();
        LauncherActivity link = new LauncherActivity();
        link.setIntent(invite);
        link.onCreate(null);
        link.onResume();
        assert link.finished && link.invites == 1 && LauncherActivity.importScreen == picker;
        LauncherActivity.finishImport("cancelled");
        picker.onResume();
        assert picker.pick.enabled && !picker.finished && picker.managed;
        LauncherActivity.importing = true;
        picker.showImport();
        LauncherActivity other = new LauncherActivity();
        other.setIntent(ordinary);
        other.onCreate(null);
        LauncherActivity.finishImport("bad image");
        assert other.pick.enabled && !picker.pick.enabled;
        picker.onResume();
        assert picker.pick.enabled;
        LauncherActivity.importing = true;
        picker.showImport();
        Bundle saved = new Bundle();
        picker.onSaveInstanceState(saved);
        Object retained = picker.onRetainNonConfigurationInstance();
        assert session.equals(retained);
        picker.onDestroy();
        LauncherActivity resumed = new LauncherActivity();
        resumed.retained = retained;
        resumed.setIntent(ordinary);
        resumed.onCreate(saved);
        assert !resumed.pick.enabled;
        link = new LauncherActivity();
        link.setIntent(invite);
        link.onCreate(null);
        assert link.finished && LauncherActivity.importScreen == resumed;
        resumed.data = true;
        LauncherActivity.finishImport(null);
        assert !picker.finished && picker.invites == 1 && resumed.finished;
        assert resumed.started.extras.equals(java.util.Map.of("RECOMPLAUNCHER", "1", "RL_SESSION", session));
        LauncherActivity killed = new LauncherActivity();
        killed.setIntent(launch);
        killed.data = true;
        killed.onCreate(saved);
        assert killed.started.extras.equals(java.util.Map.of("RECOMPLAUNCHER", "1"));
        HaloActivity game = new HaloActivity();
        game.setIntent(resumed.started);
        game.startUpdates(false);
        assert game.managed && !game.updater.started;
        HaloActivity recreated = new HaloActivity();
        recreated.setIntent(ordinary);
        recreated.startUpdates(game.managed);
        assert !recreated.updater.started;
        LauncherActivity fresh = new LauncherActivity();
        fresh.setIntent(launch);
        fresh.onCreate(null);
        fresh.onNewIntent(ordinary);
        fresh.onSaveInstanceState(saved);
        fresh = new LauncherActivity();
        fresh.setIntent(launch);
        fresh.data = true;
        fresh.onCreate(saved);
        assert fresh.started.extras.isEmpty();
        HaloActivity active = new HaloActivity();
        active.setIntent(fresh.started);
        fresh.started = null;
        fresh.startGame();
        assert fresh.started == null;
        active.startUpdates(false);
        assert active.updater.started;
        Dialog prompt = new Dialog();
        active.updater.dialog = prompt;
        active.onNewIntent(launch);
        active.onNewIntent(ordinary);
        File apk = File.createTempFile("open", ".apk");
        active.updater.install(active, apk);
        assert !apk.exists();
        assert prompt.dismissed && active.updater.stopped && active.managed && active.started == null;
        HaloActivity next = new HaloActivity();
        ordinary.putExtra("RECOMPLAUNCHER", "true");
        next.setIntent(ordinary);
        next.startUpdates(false);
        apk = File.createTempFile("open", ".apk");
        next.updater.install(next, apk);
        assert new File(apk.getParentFile(), UpdateProvider.APK).isFile();
        assert next.updater.started && next.started != null;
    }
}
"""
    with tempfile.TemporaryDirectory() as out:
        source = Path(out) / "LaunchTest.java"
        source.write_text(code, encoding="utf-8")
        subprocess.run(["javac", "--release", "17", "-d", out, source], check=True)
        subprocess.run(["java", "-ea", f"-Djava.io.tmpdir={out}", "-cp", out, "LaunchTest"], check=True, timeout=30)


def check_apk(folder):
    with ZipFile(folder / "OpenCE.apk") as app:
        for notice in folder.glob("*.txt"):
            if app.read("assets/" + notice.name) != notice.read_bytes():
                raise ValueError(f"{notice.name} differs from the archive")
        if app.read("assets/text-filter-NOTICE.txt") != (ROOT / "port/assets/text_filter/README.md").read_bytes():
            raise ValueError("Missing text filter notice")
        if not app.read("assets/LICENSE.txt") or "lib/arm64-v8a/libopence.so" not in app.namelist():
            raise ValueError("Missing licence or ARM64 library")


if __name__ == "__main__":
    test_launch()
    for variant in ("debug", "release"):
        check_apk(ROOT / "dist" / ("halo-android-" + variant))
