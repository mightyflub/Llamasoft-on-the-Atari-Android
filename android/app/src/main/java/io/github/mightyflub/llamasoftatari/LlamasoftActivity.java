package io.github.mightyflub.llamasoftatari;

import android.content.res.AssetManager;
import android.os.Bundle;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

/**
 * The app: SDL's activity running our native code (libmain.so: the same program as llamatron.exe), plus
 * - the files shipped inside the APK (assets/game: the docs, and the disk images when the build was given them)
 *   copied to the app's folder on the shared storage (Android/data/<app>/files/game), where the program looks
 *   for games as it looks in game\ next to the exe on Windows; the player can add disk images there over USB;
 * - the second screen of a dual-screen handheld (Ayn Thor): CompanionDisplay.
 */
public class LlamasoftActivity extends SDLActivity {
    private static final String TAG = "llamasoft";
    private CompanionDisplay companion;

    @Override
    protected String[] getLibraries() {
        return new String[] { "main" };  // SDL is linked into it
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        copyAssets();
        super.onCreate(savedInstanceState);
        companion = new CompanionDisplay(this);
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (companion != null) companion.start();
    }

    @Override
    protected void onPause() {
        if (companion != null) companion.stop();
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        if (companion != null) companion.stop();
        super.onDestroy();
    }

    // assets/game -> <external files>/game, once per version of the app (a file there says which). Files the
    // player put there themselves are left alone; ours are replaced by a new version's.
    private void copyAssets() {
        File root = getExternalFilesDir(null);
        if (root == null) root = getFilesDir();
        File marker = new File(root, "game/.copied");
        String version = "";
        try {
            version = String.valueOf(getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime);
        } catch (Exception e) {
            version = "?";
        }
        if (version.equals(readText(marker))) return;
        try {
            copyTree(getAssets(), "game", new File(root, "game"));
            writeText(marker, version);
        } catch (IOException e) {
            Log.w(TAG, "copying the app's files: " + e);
        }
    }

    private static void copyTree(AssetManager am, String path, File to) throws IOException {
        String[] names = am.list(path);
        if (names == null || names.length == 0) {  // a file
            to.getParentFile().mkdirs();
            try (InputStream in = am.open(path); OutputStream out = new FileOutputStream(to)) {
                byte[] buf = new byte[1 << 16];
                for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
            }
            return;
        }
        to.mkdirs();
        for (String name : names) copyTree(am, path + "/" + name, new File(to, name));
    }

    private static String readText(File f) {
        try (InputStream in = new java.io.FileInputStream(f)) {
            byte[] b = new byte[256];
            int n = in.read(b);
            return n > 0 ? new String(b, 0, n, "UTF-8") : "";
        } catch (IOException e) {
            return "";
        }
    }

    private static void writeText(File f, String s) throws IOException {
        f.getParentFile().mkdirs();
        try (OutputStream out = new FileOutputStream(f)) {
            out.write(s.getBytes("UTF-8"));
        }
    }
}
