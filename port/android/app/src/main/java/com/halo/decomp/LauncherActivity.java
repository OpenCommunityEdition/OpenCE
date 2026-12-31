package com.halo.decomp;

import android.app.Activity;
import android.content.ContentResolver;
import android.content.Intent;
import android.graphics.Color;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.ParcelFileDescriptor;
import android.provider.Settings;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.OutputStream;
import java.nio.channels.FileChannel;

/**
 * Starts the game once its data is in place.
 *
 * The game reads the Xbox game data (the folder holding maps/) from the
 * app's external files directory, /sdcard/Android/data/com.halo.decomp/files.
 * If it is missing, this screen lets the player pick an Xbox disc image of
 * the game (.xiso or .iso, any version) with the system file picker, and
 * copies its maps folder there (XisoExtractor), as the desktop games do; or
 * they can push the maps folder with adb.
 */
public class LauncherActivity extends Activity {
    private static final int PICK_IMAGE = 1;

    private File dataRoot;
    private TextView status;
    private ProgressBar progress;
    private Button pick;
    private boolean managed;
    private String session;

    // One worker writes maps.partial. Only the UI thread attaches a screen or delivers its result.
    private static boolean importing;
    private static LauncherActivity importScreen;
    private static final Handler handler = new Handler(Looper.getMainLooper());

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        dataRoot = getExternalFilesDir(null);
        // created by the app, so that files pushed into it with adb stay
        // readable (a directory adb creates there belongs to the shell user)
        if (dataRoot != null)
            new File(dataRoot, "maps").mkdirs();
        passOnHardwareId();
        passOnInvite(getIntent());
        // Another task can deliver the link to a new activity during an import.
        if (importing && savedInstanceState == null && Intent.ACTION_VIEW.equals(getIntent().getAction())) {
            finish();
            return;
        }
        managed = savedInstanceState != null ? savedInstanceState.getBoolean("launcher-updates")
            : "1".equals(getIntent().getStringExtra("RECOMPLAUNCHER"));
        session = savedInstanceState == null ? takeSession(getIntent()) : (String)getLastNonConfigurationInstance();
        if (!importing && haveData()) {
            startGame();
            return;
        }
        buildInterface();
        if (importing)
            showImport();
    }

    /**
     * An internet play invite link the app was opened with: the game
     * (port/linux/src/p2p.c) picks it up from join_link.txt, whether it is
     * starting now or already running.
     */
    private void passOnInvite(Intent intent) {
        if (intent == null || !Intent.ACTION_VIEW.equals(intent.getAction()) || intent.getData() == null
            || dataRoot == null)
            return;
        // written whole under another name, then renamed: the game never
        // reads it half written
        File partial = new File(dataRoot, "join_link.txt.tmp");
        try (OutputStream out = new FileOutputStream(partial)) {
            out.write(intent.getData().toString().getBytes("UTF-8"));
        } catch (java.io.IOException e) {
            // the link is lost; the player can copy it instead
            partial.delete();
            return;
        }
        if (!partial.renameTo(new File(dataRoot, "join_link.txt")))
            partial.delete();
    }

    /**
     * This device's ANDROID_ID (the app's own: one per app signing key and
     * user, until a factory reset), which native code cannot read: the game
     * (port/linux/src/p2p.c) hashes it from hardware_id.txt into the
     * hardware id a host it joins is told.
     */
    private void passOnHardwareId() {
        String id;

        if (dataRoot == null)
            return;
        try {
            id = Settings.Secure.getString(getContentResolver(), Settings.Secure.ANDROID_ID);
        } catch (RuntimeException e) {
            return;
        }
        if (id == null || id.isEmpty())
            return;
        File partial = new File(dataRoot, "hardware_id.txt.tmp");
        try (OutputStream out = new FileOutputStream(partial)) {
            out.write(id.getBytes("UTF-8"));
        } catch (java.io.IOException e) {
            partial.delete();
            return;
        }
        if (!partial.renameTo(new File(dataRoot, "hardware_id.txt")))
            partial.delete();
    }

    private boolean haveData() {
        return dataRoot != null && new File(dataRoot, "maps/ui.map").isFile();
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        passOnInvite(intent);
        // An invite during the import belongs to the game already being opened.
        if (!Intent.ACTION_VIEW.equals(intent.getAction())) {
            setIntent(intent);
            managed = "1".equals(intent.getStringExtra("RECOMPLAUNCHER"));
            session = takeSession(intent);
        }
    }

    @Override
    protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        state.putBoolean("launcher-updates", managed);
    }

    // A rotation can keep the current launch. A saved bundle can outlive it.
    @Override
    public Object onRetainNonConfigurationInstance() {
        return session;
    }

    private String takeSession(Intent intent) {
        String value = intent.getStringExtra("RL_SESSION");
        intent.removeExtra("RL_SESSION");
        if (!managed || !Intent.ACTION_MAIN.equals(intent.getAction()) || value == null)
            return null;
        if (value.length() < 256 && value.matches("tcp:[0-9]{1,5}:[a-zA-Z0-9_-]+")) {
            int port = Integer.parseInt(value.substring(4, value.indexOf(':', 4)));
            if (port > 0 && port <= 65535)
                return value;
        }
        Log.w("Halo", "RecompLauncher sent an invalid achievement session");
        return null;
    }

    private void startGame() {
        if (isFinishing() || isDestroyed())
            return;
        Intent game = new Intent(this, HaloActivity.class);

        if (managed)
            game.putExtra("RECOMPLAUNCHER", "1");
        if (managed && session != null)
            game.putExtra("RL_SESSION", session);
        if (Intent.ACTION_VIEW.equals(getIntent().getAction()))
            game.setAction(Intent.ACTION_VIEW);
        session = null;
        startActivity(game);
        finish();
    }

    private int dp(float value) {
        return (int) TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, value,
            getResources().getDisplayMetrics());
    }

    private void buildInterface() {
        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        layout.setGravity(Gravity.CENTER);
        layout.setPadding(dp(48), dp(24), dp(48), dp(24));
        layout.setBackgroundColor(Color.rgb(12, 16, 20));

        TextView title = new TextView(this);
        title.setText("OpenCE needs its game data");
        title.setTextColor(Color.WHITE);
        title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 24);
        title.setGravity(Gravity.CENTER);
        layout.addView(title);

        TextView message = new TextView(this);
        message.setText("Choose an Xbox disc image of Halo: Combat Evolved (an .iso or .xiso file, any "
            + "version) on this device. Its maps folder is copied into the app's storage (about 1.8 GB), "
            + "and you can delete the image afterwards.\n\n"
            + "You can also copy a maps folder from a computer:\n"
            + "adb push <folder with maps>/. " + (dataRoot != null ? dataRoot.getAbsolutePath() : "") + "/");
        message.setTextColor(Color.rgb(200, 205, 210));
        message.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        message.setGravity(Gravity.CENTER);
        message.setPadding(0, dp(16), 0, dp(16));
        layout.addView(message);

        pick = new Button(this);
        Button mccImport = new Button(this);
        mccImport.setText("Import MCC maps");
        mccImport.setOnClickListener(v -> startActivity(new Intent(this, MccImportActivity.class)));
        layout.addView(mccImport);
        pick.setText("Choose disc image");
        pick.setOnClickListener(v -> {
            // (disc images have no MIME type of their own: any file, checked
            // when it is read)
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("*/*");
            startActivityForResult(intent, PICK_IMAGE);
        });
        layout.addView(pick, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT,
            LinearLayout.LayoutParams.WRAP_CONTENT));

        progress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progress.setMax(1000);
        progress.setVisibility(View.GONE);
        LinearLayout.LayoutParams progressLayout = new LinearLayout.LayoutParams(dp(480),
            LinearLayout.LayoutParams.WRAP_CONTENT);
        progressLayout.topMargin = dp(16);
        layout.addView(progress, progressLayout);

        status = new TextView(this);
        status.setTextColor(Color.rgb(160, 200, 160));
        status.setGravity(Gravity.CENTER);
        status.setPadding(0, dp(8), 0, 0);
        layout.addView(status);

        setContentView(layout);
        pick.requestFocus();
    }

    @Override
    protected void onResume() {
        super.onResume();
        // data pushed with adb while this screen was open
        if (pick == null || isFinishing())
            return;
        if (importing) {
            if (importScreen != this)
                showImport();
        } else if (haveData()) {
            startGame();
        } else if (!pick.isEnabled()) {
            progress.setVisibility(View.GONE);
            status.setText("");
            pick.setEnabled(true);
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (importing || requestCode != PICK_IMAGE || resultCode != RESULT_OK || data == null || data.getData() == null)
            return;
        Uri image = data.getData();
        importing = true;
        showImport();
        ContentResolver resolver = getContentResolver();
        File root = dataRoot;
        new Thread(() -> importImage(resolver, image, root)).start();
    }

    private void showImport() {
        importScreen = this;
        pick.setEnabled(false);
        progress.setVisibility(View.VISIBLE);
        status.setText("Reading the disc image...");
    }

    @Override
    protected void onDestroy() {
        if (importScreen == this)
            importScreen = null;
        super.onDestroy();
    }

    private static void report(String text, int permille) {
        handler.post(() -> {
            if (importScreen == null)
                return;
            importScreen.status.setText(text);
            if (permille >= 0)
                importScreen.progress.setProgress(permille);
        });
    }

    private static void finishImport(String error) {
        handler.post(() -> {
            LauncherActivity screen = importScreen;
            importScreen = null;
            importing = false;
            if (screen == null || screen.isFinishing())
                return;
            if (error == null && screen.haveData()) {
                screen.startGame();
                return;
            }
            screen.status.setText(error != null ? error : "The extraction finished but maps/ui.map is missing.");
            screen.progress.setVisibility(View.GONE);
            screen.pick.setEnabled(true);
            screen.pick.requestFocus();
        });
    }

    private static void importImage(ContentResolver resolver, Uri image, File dataRoot) {
        try (ParcelFileDescriptor descriptor = resolver.openFileDescriptor(image, "r")) {
            if (descriptor == null)
                throw new java.io.IOException("the file could not be opened");
            try (FileInputStream in = new FileInputStream(descriptor.getFileDescriptor())) {
                FileChannel channel = in.getChannel();

                XisoExtractor.extractMaps(channel, dataRoot, (file, done, total) ->
                    report("Extracting maps/" + file + " (" + (done >> 20) + " of " + (total >> 20) + " MB)",
                        total > 0 ? (int) (done * 1000 / total) : 0));
            }
            finishImport(null);
        } catch (XisoExtractor.ExtractException exception) {
            finishImport(exception.getMessage());
        } catch (Exception exception) {
            finishImport("Extracting failed: " + exception.getMessage());
        }
    }
}
