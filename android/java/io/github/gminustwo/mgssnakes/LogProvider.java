// The session logs, read-only, for the share sheet (TwinSnakesRecompActivity.shareLogs): only files in
// the app's own logs folder (Android/data/<package>/files/logs), by name. Its authority is the
// package's name + ".logs" (the manifest; tools/build_android.* rename it with the package).
package io.github.gminustwo.mgssnakes;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;

import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;

public class LogProvider extends ContentProvider {
    static File logsDir(Context c) {
        File files = c.getExternalFilesDir(null);
        return files == null ? null : new File(files, "logs");
    }

    /** content://<package>.logs/<name> for a log in the logs folder; null for anything else. */
    static Uri uriFor(Context c, File f) {
        File dir = logsDir(c);
        try {
            if (dir == null || !f.getCanonicalFile().getParentFile().equals(dir.getCanonicalFile()) || !f.isFile()) return null;
        } catch (IOException e) {
            return null;
        }
        return new Uri.Builder().scheme("content").authority(c.getPackageName() + ".logs").appendPath(f.getName()).build();
    }

    private File fileFor(Uri uri) throws FileNotFoundException {
        File dir = logsDir(getContext());
        String name = uri.getLastPathSegment();
        if (dir == null || name == null || name.contains("/") || !name.endsWith(".log")) throw new FileNotFoundException(String.valueOf(uri));
        File f = new File(dir, name);
        if (!f.isFile()) throw new FileNotFoundException(String.valueOf(uri));
        return f;
    }

    @Override
    public boolean onCreate() {
        return true;
    }

    @Override
    public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
        if (!"r".equals(mode)) throw new SecurityException("read-only");
        return ParcelFileDescriptor.open(fileFor(uri), ParcelFileDescriptor.MODE_READ_ONLY);
    }

    @Override
    public Cursor query(Uri uri, String[] projection, String selection, String[] selectionArgs, String sortOrder) {
        File f;
        try {
            f = fileFor(uri);
        } catch (FileNotFoundException e) {
            return null;
        }
        String[] cols = projection != null ? projection : new String[] {OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE};
        MatrixCursor c = new MatrixCursor(cols, 1);
        Object[] row = new Object[cols.length];
        for (int i = 0; i < cols.length; i++) {
            if (OpenableColumns.DISPLAY_NAME.equals(cols[i])) row[i] = f.getName();
            else if (OpenableColumns.SIZE.equals(cols[i])) row[i] = f.length();
        }
        c.addRow(row);
        return c;
    }

    @Override
    public String getType(Uri uri) {
        return "text/plain";
    }

    @Override
    public Uri insert(Uri uri, ContentValues values) {
        throw new UnsupportedOperationException("read-only");
    }

    @Override
    public int delete(Uri uri, String selection, String[] selectionArgs) {
        throw new UnsupportedOperationException("read-only");
    }

    @Override
    public int update(Uri uri, ContentValues values, String selection, String[] selectionArgs) {
        throw new UnsupportedOperationException("read-only");
    }
}
