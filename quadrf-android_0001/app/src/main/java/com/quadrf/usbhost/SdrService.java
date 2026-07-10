package com.quadrf.usbhost;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.Service;
import android.content.Intent;
import android.os.Build;
import android.os.IBinder;
import android.util.Log;

import androidx.core.app.NotificationCompat;

/*
 * Verbatim citation from Android documentation:
 * "A Service is an application component that can perform long-running operations
 * in the background and does not provide a user interface."
 * Source: developer.android.com/guide/components/services
 */
public class SdrService extends Service {
    private static final String TAG = "SdrService";
    private static final String CHANNEL_ID = "SdrServiceChannel";
    private static final int NOTIFICATION_ID = 1;

    private native void startSdrBackend(int usbFileDescriptor);
    private native void stopSdrBackend();

    static {
        System.loadLibrary("quadrf_sdr_jni");
    }

    @Override
    public void onCreate() {
        super.onCreate();
        createNotificationChannel();
        startForeground(NOTIFICATION_ID, createNotification());
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        if (intent != null && intent.hasExtra("fileDescriptor")) {
            int fd = intent.getIntExtra("fileDescriptor", -1);
            if (fd >= 0) {
                Log.i(TAG, "Starting SDR backend with fd=" + fd);
                startSdrBackend(fd);
            }
        }
        return START_STICKY;
    }

    @Override
    public void onDestroy() {
        Log.i(TAG, "Stopping SDR backend");
        stopSdrBackend();
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    private void createNotificationChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            NotificationChannel channel = new NotificationChannel(
                    CHANNEL_ID,
                    "SDR Service",
                    NotificationManager.IMPORTANCE_LOW
            );
            NotificationManager manager = getSystemService(NotificationManager.class);
            if (manager != null) {
                manager.createNotificationChannel(channel);
            }
        }
    }

    private Notification createNotification() {
        return new NotificationCompat.Builder(this, CHANNEL_ID)
                .setContentTitle("Quad RF SDR")
                .setContentText("Receiving IQ data...")
                .setSmallIcon(android.R.drawable.ic_menu_camera)
                .build();
    }
}
