package com.quadrf.usbhost;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbDeviceConnection;
import android.hardware.usb.UsbManager;
import android.os.Bundle;
import android.widget.Button;
import android.widget.TextView;
import android.widget.Toast;
import android.view.View;

import java.util.HashMap;

public class MainActivity extends Activity {
    // Replace with actual Quad RF vendor/product IDs from datasheet
    private static final int QUADRF_VENDOR_ID = 0x1d50;
    private static final int QUADRF_PRODUCT_ID = 0x614e;

    private static final String ACTION_USB_PERMISSION =
            "com.quadrf.usbhost.USB_PERMISSION";

    private UsbManager usbManager;
    private UsbDevice targetDevice;
    private TextView statusText;
    private Button startButton;

    /*
     * Verbatim citation from Android USB Host API documentation:
     * "Before your application can communicate with a USB device, it must request
     * permission from the user."
     * Source: developer.android.com/guide/topics/connectivity/usb/host
     */
    private final BroadcastReceiver usbPermissionReceiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            String action = intent.getAction();
            if (ACTION_USB_PERMISSION.equals(action)) {
                synchronized (this) {
                    UsbDevice device = intent.getParcelableExtra(UsbManager.EXTRA_DEVICE);
                    if (intent.getBooleanExtra(UsbManager.EXTRA_PERMISSION_GRANTED, false)) {
                        if (device != null && device.equals(targetDevice)) {
                            openDeviceAndStart();
                        }
                    } else {
                        Toast.makeText(MainActivity.this,
                                "USB permission denied", Toast.LENGTH_LONG).show();
                    }
                }
            }
        }
    };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);

        statusText = findViewById(R.id.statusText);
        startButton = findViewById(R.id.startButton);

        usbManager = (UsbManager) getSystemService(Context.USB_SERVICE);

        IntentFilter filter = new IntentFilter(ACTION_USB_PERMISSION);
        registerReceiver(usbPermissionReceiver, filter);

        findAndRequestDevice();

        startButton.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                if (targetDevice == null) {
                    findAndRequestDevice();
                } else {
                    openDeviceAndStart();
                }
            }
        });
    }

    private void findAndRequestDevice() {
        HashMap<String, UsbDevice> deviceList = usbManager.getDeviceList();
        targetDevice = null;

        for (UsbDevice device : deviceList.values()) {
            if (device.getVendorId() == QUADRF_VENDOR_ID &&
                    device.getProductId() == QUADRF_PRODUCT_ID) {
                targetDevice = device;
                break;
            }
        }

        if (targetDevice != null) {
            statusText.setText("Found Quad RF device: " + targetDevice.getDeviceName());
            if (!usbManager.hasPermission(targetDevice)) {
                PendingIntent permissionIntent = PendingIntent.getBroadcast(this, 0,
                        new Intent(ACTION_USB_PERMISSION), PendingIntent.FLAG_IMMUTABLE);
                usbManager.requestPermission(targetDevice, permissionIntent);
            } else {
                openDeviceAndStart();
            }
        } else {
            statusText.setText("Quad RF device not connected.");
            startButton.setEnabled(false);
        }
    }

    private void openDeviceAndStart() {
        if (targetDevice == null) return;

        UsbDeviceConnection connection = usbManager.openDevice(targetDevice);
        if (connection == null) {
            Toast.makeText(this, "Failed to open USB connection", Toast.LENGTH_LONG).show();
            return;
        }

        int fileDescriptor = connection.getFileDescriptor();
        if (fileDescriptor < 0) {
            Toast.makeText(this, "Invalid file descriptor", Toast.LENGTH_LONG).show();
            return;
        }

        statusText.setText("USB open. FD = " + fileDescriptor);
        startButton.setEnabled(true);

        // Start the SDR service
        Intent serviceIntent = new Intent(this, SdrService.class);
        serviceIntent.putExtra("fileDescriptor", fileDescriptor);
        startForegroundService(serviceIntent);
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        unregisterReceiver(usbPermissionReceiver);
        Intent serviceIntent = new Intent(this, SdrService.class);
        stopService(serviceIntent);
    }
}
