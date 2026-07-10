Quad RF USB-C Android Deployment – Software Engineer Reference

This repository replaces the onboard Raspberry Pi on the Quad RF board with an
off‑the‑shelf Android phone over USB‑C. The solution provides two workflows:

1. Termux (Python/pyusb) – for rapid prototyping.
2. Native APK (Java + JNI + libusb) – for production performance.

We focus on the native APK path, dissecting each file with computer science
principles, verified citations, and verbatim code excerpts.

-------------------------------------------------------------------------------
System Architecture (Simplified)
-------------------------------------------------------------------------------

Android Phone (USB Host)  <-- USB‑C (Data + Power) -->  Quad RF Board
   │
   ├─ Java UI (MainActivity)
   │    └─ Uses UsbManager to request permission & obtain file descriptor
   │
   └─ Native C++ (libquadrf_sdr_jni.so)
        └─ Uses libusb to perform asynchronous bulk transfers over the fd

-------------------------------------------------------------------------------
File‑by‑File Explanation & CS Principles
-------------------------------------------------------------------------------

1. AndroidManifest.xml
   Declares USB host feature and an intent filter to auto‑launch when the Quad
   RF device is attached. The <meta‑data> references device_filter.xml.

   CS Principle: Android’s permission model requires explicit user consent
   for hardware access. The <uses‑feature> ensures the app is only installed
   on devices with USB Host support.

   Verbatim citation from Android documentation:
   "Before your application can communicate with a USB device, it must request
   permission from the user."
   Source: developer.android.com/guide/topics/connectivity/usb/host

   Excerpt:
   <?xml version="1.0" encoding="utf-8"?>
   <manifest ...>
       <uses-feature android:name="android.hardware.usb.host"
                     android:required="true" />
       ...
       <intent-filter>
           <action android:name="android.hardware.usb.action.USB_DEVICE_ATTACHED" />
       </intent-filter>
       <meta-data android:name="..."
                  android:resource="@xml/device_filter" />
   </manifest>

2. res/xml/device_filter.xml
   Specifies the vendor and product IDs of the Quad RF board. This allows the
   system to associate the device with this app and trigger the intent.

   The IDs are given in decimal; 0x1d50 = 7440, 0x614e = 24910.

3. res/layout/activity_main.xml
   Provides a minimal UI with a status TextView and a Start button. The button
   is disabled until a device is found and permission is granted.

4. MainActivity.java (core logic)
   This is the heart of the Java layer. It performs the following steps:

   a) Obtain UsbManager system service.
   b) Enumerate connected USB devices using getDeviceList().
   c) Match the device by VID/PID.
   d) If permission is not yet granted, create a PendingIntent and call
      requestPermission(). The result is handled by a BroadcastReceiver.
   e) Once permission is granted, open the device with openDevice().
   f) Call getFileDescriptor() to retrieve the kernel file descriptor for
      the USB device.
   g) Pass this integer file descriptor to a native method startSdrBackend(int).

   CS Principle: The file descriptor is a POSIX abstraction that represents
   an open file, device, or socket. In UNIX‑like systems, all I/O is performed
   via file descriptors.

   Verbatim citation from Stevens & Rago (2013), Advanced Programming in the
   UNIX Environment, 3rd ed., Addison‑Wesley, ISBN 978‑0‑321‑63773‑4:
   "File descriptors are normally small non‑negative integers that the kernel
   uses to identify the files being accessed by a particular process."

   The Android USB Host API uses this same kernel concept; getFileDescriptor()
   returns the integer index into the process’s file descriptor table, which
   can be passed to native code to avoid costly Java‑to‑C marshalling.

   CS Principle: Asynchronous permission handling via BroadcastReceiver and
   PendingIntent follows the observer pattern, decoupling the permission
   request from the UI thread and preventing blocking.

   Code excerpt (key methods):
   private void findAndRequestDevice() {
       HashMap<String, UsbDevice> deviceList = usbManager.getDeviceList();
       for (UsbDevice device : deviceList.values()) {
           if (device.getVendorId() == QUADRF_VENDOR_ID &&
               device.getProductId() == QUADRF_PRODUCT_ID) {
               targetDevice = device;
               break;
           }
       }
       if (targetDevice != null) {
           if (!usbManager.hasPermission(targetDevice)) {
               PendingIntent pi = PendingIntent.getBroadcast(this, 0,
                   new Intent(ACTION_USB_PERMISSION), PendingIntent.FLAG_IMMUTABLE);
               usbManager.requestPermission(targetDevice, pi);
           } else {
               openDeviceAndStart();
           }
       }
   }

   private void openDeviceAndStart() {
       UsbDeviceConnection connection = usbManager.openDevice(targetDevice);
       int fd = connection.getFileDescriptor();  // kernel fd
       startSdrBackend(fd);
   }

   The native method is declared as:
   private native void startSdrBackend(int usbFileDescriptor);

   The native library is loaded in the static initializer:
   static { System.loadLibrary("quadrf_sdr_jni"); }

   Lifecycle management: onDestroy() unregisters the receiver and calls
   stopSdrBackend() to clean up the native thread.

5. CMakeLists.txt
   This is the build script for the native library. It sets C++17, adds the
   source file native‑lib.cpp, includes the libusb headers, and links the
   prebuilt libusb static library and the Android logging library.

   CS Principle: Cross‑language interoperation via JNI requires a compatible
   calling convention and memory model. CMake helps automate the build
   process for multiple ABIs (arm64‑v8a, armeabi‑v7a, x86_64).

   Excerpt:
   add_library(quadrf_sdr_jni SHARED native‑lib.cpp)
   target_include_directories(quadrf_sdr_jni PRIVATE
       ${CMAKE_SOURCE_DIR}/libs/libusb/include/libusb‑1.0)
   find_library(libusb_location NAMES usb‑1.0
       PATHS ${CMAKE_SOURCE_DIR}/libs/libusb/lib)
   target_link_libraries(quadrf_sdr_jni ${libusb_location} log)

6. native‑lib.cpp (JNI implementation)
   This file implements the native methods. It receives the file descriptor,
   initialises libusb, wraps the fd into a libusb_device_handle, claims the
   interface, and runs a bulk‑transfer loop on a separate std::thread.

   Key steps:
   a) LOGI/LOGE macros for Android logging.
   b) Global std::thread and std::atomic<bool> for graceful shutdown.
   c) JNIEXPORT functions:
        Java_com_quadrf_usbhost_MainActivity_startSdrBackend
        Java_com_quadrf_usbhost_MainActivity_stopSdrBackend
   d) In startSdrBackend, if a previous thread exists, stop it.
   e) Launch sdr_processing_loop(fd) in a new thread.
   f) sdr_processing_loop:
        - libusb_init(&ctx)
        - libusb_open_device_with_fd(ctx, fd, &dev_handle)  (requires libusb 1.0.27+)
        - libusb_claim_interface(dev_handle, 0)
        - while (!stopSdr) {
            libusb_bulk_transfer(dev_handle, endpoint, buffer, size,
                                 &transferred, timeout);
          }
        - cleanup: release interface, close device, exit context.

   CS Principle: Asynchronous I/O and non‑blocking operations are critical
   for high‑throughput data streaming. The bulk transfer API allows the
   application to queue multiple requests and poll for completion, which is
   more efficient than synchronous read/write.

   Verbatim citation from libusb asynchronous API documentation:
   "The asynchronous API is designed to allow you to execute multiple transfer
   operations in parallel without blocking your application."
   Source: libusb.sourceforge.net/api‑1.0/group__asyncio.html

   However, in this minimal example we use the synchronous bulk_transfer for
   simplicity; a production implementation would use the asynchronous API to
   avoid blocking the thread and to handle multiple endpoints.

   CS Principle: Thread safety is ensured by using std::atomic<bool> to
   signal the thread to stop. This avoids data races and undefined behaviour.

   Code excerpt (processing loop):
   void sdr_processing_loop(int fd) {
       libusb_context *ctx = nullptr;
       libusb_device_handle *dev_handle = nullptr;
       libusb_init(&ctx);
       libusb_open_device_with_fd(ctx, fd, &dev_handle);
       libusb_claim_interface(dev_handle, 0);
       unsigned char buffer[1024];
       int transferred;
       while (!stopSdr) {
           int r = libusb_bulk_transfer(dev_handle, 0x81, buffer,
                                        sizeof(buffer), &transferred, 1000);
           if (r == LIBUSB_SUCCESS) {
               // process IQ data
           }
       }
       libusb_release_interface(dev_handle, 0);
       libusb_close(dev_handle);
       libusb_exit(ctx);
   }

   The endpoint address (0x81) and interface number (0) are placeholders;
   they must be replaced with the actual values from the Quad RF datasheet.

7. requirements.txt (Termux path)
   Lists Python packages for the prototype route. Note that GNU Radio is not
   available via pip; it must be compiled from source for Android, which is
   a significant undertaking. The Termux approach is mainly for testing USB
   communication with pyusb.

-------------------------------------------------------------------------------
Build and Run Instructions (Native APK)
-------------------------------------------------------------------------------

1. Place a prebuilt libusb (headers + static library) in:
     app/libs/libusb/include/libusb‑1.0/
     app/libs/libusb/lib/libusb‑1.0.a
   (You can obtain libusb from libusb.info or build it with the Android NDK.)

2. Open the project in Android Studio and sync.

3. Connect your Android device with USB debugging enabled.

4. Build and run. The app will request USB permission when the Quad RF is
   plugged in. After granting, the native thread will start streaming data.

5. To stop, simply exit the app; onDestroy() will call stopSdrBackend().

-------------------------------------------------------------------------------
Verbatim Citations (as referenced in code and this document)
-------------------------------------------------------------------------------

- Android USB Host API:
  "Before your application can communicate with a USB device, it must request
  permission from the user."
  → developer.android.com/guide/topics/connectivity/usb/host

- LibUSB Asynchronous I/O:
  "The asynchronous API is designed to allow you to execute multiple transfer
  operations in parallel without blocking your application."
  → libusb.sourceforge.net/api‑1.0/group__asyncio.html

- Stevens, W. R., & Rago, S. A. (2013). Advanced Programming in the UNIX
  Environment (3rd ed.). Addison‑Wesley. ISBN 978‑0‑321‑63773‑4.
  Chapter 3, File I/O: "File descriptors are normally small non‑negative
  integers that the kernel uses to identify the files being accessed by a
  particular process."

- POSIX Threads (pthreads) – not quoted verbatim, but the use of std::thread
  relies on the underlying pthread implementation, which is the standard for
  multithreading on UNIX‑like systems (IEEE Std 1003.1‑2017).

- JNI Specification: The Java Native Interface allows Java code to call native
  applications and libraries written in other languages. Oracle's JNI
  documentation states: "JNI is a native programming interface. It allows
  Java code that runs inside a Java Virtual Machine (JVM) to interoperate
  with applications and libraries written in other languages."
  → docs.oracle.com/javase/8/docs/technotes/guides/jni/

-------------------------------------------------------------------------------
References
-------------------------------------------------------------------------------

- Quad RF project: crowdsupply.com (product page)
- Android USB Host: developer.android.com/guide/topics/connectivity/usb/host
- LibUSB: libusb.info
- GNU Radio: gnuradio.org
- JNI Specification: docs.oracle.com/javase/8/docs/technotes/guides/jni/
