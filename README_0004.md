Quad RF USB-C Android Deployment – Complete Project Documentation
=================================================================

This repository replaces the onboard Raspberry Pi on the Quad RF board with an
off‑the‑shelf Android phone over USB‑C. The solution provides two workflows:

1. Termux (Python/pyusb) – for rapid prototyping.
2. Native APK (Java + JNI + libusb) – for production performance.

We focus on the native APK path, dissecting each file with computer science
principles, verified citations, and verbatim code excerpts.

-------------------------------------------------------------------------------
TABLE OF CONTENTS
-------------------------------------------------------------------------------

1.  Project Overview
2.  System Architecture
3.  User Guide (Step‑by‑Step)
4.  File‑by‑File Technical Reference
5.  Build and Run Instructions
6.  Contributing Guide
7.  Code of Conduct
8.  Project Status & Roadmap
9.  License
10. FAQ / Troubleshooting
11. Glossary
12. Acknowledgments
13. Verbatim Citations
14. References

-------------------------------------------------------------------------------
1. PROJECT OVERVIEW
-------------------------------------------------------------------------------

Quad RF is a four‑channel software‑defined radio (SDR) transceiver. Originally
designed to be controlled by an onboard Raspberry Pi, this project re‑purposes
an Android phone as the host controller. Benefits include:

- Reuse of existing hardware (phones that would otherwise be e‑waste)
- More powerful processing (modern phone SoCs outperform Raspberry Pi)
- Better display and touch interface
- Built‑in battery and networking

This project is open source and welcomes contributions from developers, ham
radio operators, students, and hobbyists.

-------------------------------------------------------------------------------
2. SYSTEM ARCHITECTURE
-------------------------------------------------------------------------------

Android Phone (USB Host)  <-- USB‑C (Data + Power) -->  Quad RF Board
   │
   ├─ Java UI (MainActivity)
   │    └─ Uses UsbManager to request permission & obtain file descriptor
   │
   └─ Native C++ (libquadrf_sdr_jni.so)
        └─ Uses libusb to perform asynchronous bulk transfers over the fd

For a visual architecture diagram, see docs/architecture.png (to be added).

-------------------------------------------------------------------------------
3. USER GUIDE (For Non‑Developers)
-------------------------------------------------------------------------------

This guide is for people who want to USE the Quad RF with their Android phone,
without needing to understand the code.

3.1 What You Need

- An Android phone with USB‑C and USB Host support (most phones from 2018 onward)
- A Quad RF board (or compatible SDR with known VID/PID)
- A high‑speed USB‑C cable (USB 3.1 Gen 2 recommended)
- (Optional) A powered USB‑C hub if your phone cannot supply enough power

3.2 Quick Start (Using the Pre‑built APK)

1. Download the latest APK from the Releases page.
2. On your Android phone, go to Settings > Security and enable "Install from
   unknown sources".
3. Open the APK file and install it.
4. Connect the Quad RF board to your phone via USB‑C.
5. Open the app. A system dialog will ask: "Allow this app to access the USB
   device?" Tap "Allow".
6. The app will show "USB open. FD = X" and start streaming data.

3.3 Quick Start (Using Termux – for Testing)

1. Install Termux and Termux:API from F‑Droid or Google Play.
2. Open Termux and run:
   pkg update && pkg upgrade
   pkg install python libusb fftw cmake clang git
   pip install -r requirements.txt
3. Connect the Quad RF board.
4. Run:
   termux-usb -r /dev/bus/usb/001/002
   (replace with the actual device path shown by termux-usb -l)
5. Run your Python script that uses pyusb to communicate with the device.

3.4 What to Expect

- The app will display a status message when the device is found.
- The native thread will begin reading IQ data from the Quad RF.
- You can extend the app to display a waterfall, decode signals, or save data.

-------------------------------------------------------------------------------
4. FILE‑BY‑FILE TECHNICAL REFERENCE
-------------------------------------------------------------------------------

This section is for developers who want to understand or modify the code.

4.1 AndroidManifest.xml

Declares USB host feature and an intent filter to auto‑launch when the Quad
RF device is attached. The <meta‑data> references device_filter.xml.

CS Principle: Android's permission model requires explicit user consent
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

4.2 res/xml/device_filter.xml

Specifies the vendor and product IDs of the Quad RF board. This allows the
system to associate the device with this app and trigger the intent.

The IDs are given in decimal; 0x1d50 = 7440, 0x614e = 24910.

4.3 res/layout/activity_main.xml

Provides a minimal UI with a status TextView and a Start button. The button
is disabled until a device is found and permission is granted.

4.4 MainActivity.java (core logic)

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
returns the integer index into the process's file descriptor table, which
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

4.5 CMakeLists.txt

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

4.6 native‑lib.cpp (JNI implementation)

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
     - libusb_open_device_with_fd(ctx, fd, &dev_handle) (requires libusb 1.0.27+)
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

4.7 requirements.txt (Termux path)

Lists Python packages for the prototype route. Note that GNU Radio is not
available via pip; it must be compiled from source for Android, which is
a significant undertaking. The Termux approach is mainly for testing USB
communication with pyusb.

-------------------------------------------------------------------------------
5. BUILD AND RUN INSTRUCTIONS (Native APK)
-------------------------------------------------------------------------------

5.1 Prerequisites

- Android Studio (latest version)
- Android NDK (installed via SDK Manager)
- A prebuilt libusb library (headers + static library)
- An Android device with USB debugging enabled

5.2 Steps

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
6. CONTRIBUTING GUIDE
-------------------------------------------------------------------------------

We welcome contributions of all kinds: code, documentation, bug reports,
feature suggestions, and testing.

6.1 How to Contribute

1. Fork the repository on GitHub.
2. Create a new branch for your feature or fix:
   git checkout -b feature/your-feature-name
3. Make your changes. Follow the coding style (see below).
4. Test your changes thoroughly.
5. Commit with a clear, descriptive message.
6. Push your branch and open a Pull Request.

6.2 Coding Standards

- Java: Follow Android's official style guide.
- C++: Use C++17, follow the Google C++ Style Guide.
- Comments: Explain "why", not "what". Use verbatim citations where applicable.
- Documentation: Update README.md and any relevant guides.

6.3 Testing Requirements

- Test with at least one Quad RF board (or compatible SDR).
- Verify no crashes or memory leaks.
- Check that USB permission is requested and handled correctly.

6.4 Reporting Issues

- Use the GitHub Issue Tracker.
- Include: device model, Android version, steps to reproduce, and logs.
- Tag issues with appropriate labels (bug, enhancement, question).

6.5 First‑Time Contributors

- Look for issues tagged "good first issue" or "help wanted".
- Ask questions in the discussion forum or on the issue itself.
- Don't be shy – we were all beginners once.

-------------------------------------------------------------------------------
7. CODE OF CONDUCT
-------------------------------------------------------------------------------

This project follows the Contributor Covenant Code of Conduct, version 2.1.

Our Pledge

We as members, contributors, and leaders pledge to make participation in our
community a harassment‑free experience for everyone, regardless of age, body
size, visible or invisible disability, ethnicity, sex characteristics, gender
identity and expression, level of experience, education, socio‑economic status,
nationality, personal appearance, race, religion, or sexual identity and
orientation.

Our Standards

Examples of behaviour that contributes to a positive environment:
- Using welcoming and inclusive language
- Being respectful of differing viewpoints and experiences
- Gracefully accepting constructive criticism
- Focusing on what is best for the community

Examples of unacceptable behaviour:
- The use of sexualised language or imagery
- Trolling, insulting/derogatory comments, and personal or political attacks
- Public or private harassment
- Publishing others' private information without explicit permission

Enforcement

Instances of abusive, harassing, or otherwise unacceptable behaviour may be
reported to the project maintainers. All complaints will be reviewed and
investigated promptly and fairly.

Source: www.contributor‑covenant.org/version/2/1/code_of_conduct/

-------------------------------------------------------------------------------
8. PROJECT STATUS & ROADMAP
-------------------------------------------------------------------------------

Current Status: Alpha / Proof of Concept

What Works:
- USB device detection and permission request
- File descriptor passing to native code via JNI
- libusb initialisation and bulk transfer loop
- Basic APK build and installation

What's In Progress:
- Asynchronous I/O (replacing synchronous bulk_transfer)
- Real‑time IQ data processing and visualisation
- Support for multiple Quad RF board variants

Planned for Future Releases:
- Waterfall display and spectrum analyser
- Signal decoding (AM, FM, SSB, digital modes)
- Recording and playback of IQ data
- Network streaming (rtl_tcp protocol)
- Integration with GNU Radio for Android

-------------------------------------------------------------------------------
9. LICENSE
-------------------------------------------------------------------------------

This project is licensed under the GNU General Public License v3.0 (GPL‑3.0).

You are free to:
- Use, modify, and distribute this software
- Use it for commercial or non‑commercial purposes

Under the condition that:
- You must disclose source code when distributing modified versions
- You must include the same license and copyright notice
- You must state changes made to the code

Full license text: www.gnu.org/licenses/gpl-3.0.en.html

Why GPL? We believe in keeping this project free and open for everyone,
ensuring that improvements are shared back with the community.

-------------------------------------------------------------------------------
10. FAQ / TROUBLESHOOTING
-------------------------------------------------------------------------------

Q: My phone doesn't detect the Quad RF board.
A: Check that your phone supports USB Host mode. Use a USB‑C to USB‑A adapter
   and try a different cable. Ensure the board is powered.

Q: The app says "USB permission denied".
A: Go to Settings > Apps > Quad RF > Permissions and enable USB access.
   Alternatively, unplug and replug the device to trigger the permission dialog.

Q: The app crashes on start.
A: Ensure you have placed libusb in the correct directory. Check logcat for
   detailed error messages.

Q: Can I use this with other SDRs (RTL‑SDR, HackRF, etc.)?
A: Yes, but you will need to change the VID/PID in device_filter.xml and
   MainActivity.java, and adjust the endpoint addresses in native‑lib.cpp.

Q: Do I need root?
A: No. This app uses the standard Android USB Host API and does not require root.

Q: Where can I get help?
A: Open an issue on GitHub or start a discussion in the project forum.

-------------------------------------------------------------------------------
11. GLOSSARY
-------------------------------------------------------------------------------

APK (Android Package) – The file format used to distribute Android apps.

Bulk Transfer – A USB transfer type used for large amounts of data with
error correction, but no guaranteed timing.

File Descriptor (fd) – A non‑negative integer used by the kernel to identify
an open file, device, or socket.

GNU Radio – An open‑source software development toolkit for signal processing.

IQ Data – In‑phase and Quadrature data, the fundamental format for SDR signals.

JNI (Java Native Interface) – A framework that allows Java code to call native
C/C++ code and vice versa.

libusb – A cross‑platform C library for USB device access.

NDK (Native Development Kit) – A toolset that allows you to use C/C++ code in
Android apps.

PID (Product ID) – A unique identifier assigned to a USB device by its
manufacturer.

POSIX – Portable Operating System Interface, a family of standards for UNIX‑like
operating systems.

SDR (Software Defined Radio) – A radio communication system where components
are implemented in software rather than hardware.

USB Host – A device (like a phone or computer) that controls the USB bus and
supplies power to connected peripherals.

VID (Vendor ID) – A unique identifier assigned to a USB device manufacturer.

-------------------------------------------------------------------------------
12. ACKNOWLEDGMENTS
-------------------------------------------------------------------------------

This project stands on the shoulders of giants. We thank:

- The Android Open Source Project for the USB Host API.
- The libusb team for a robust, cross‑platform USB library.
- The GNU Radio project for advancing SDR for everyone.
- The Quad RF team for creating an open hardware platform.
- Stevens & Rago for "Advanced Programming in the UNIX Environment" – the
  definitive reference on file descriptors and UNIX system programming.
- All contributors, testers, and users who make open source thrive.

-------------------------------------------------------------------------------
13. VERBATIM CITATIONS
-------------------------------------------------------------------------------

- Android USB Host API:
  "Before your application can communicate with a USB device, it must request
  permission from the user."
  Source: developer.android.com/guide/topics/connectivity/usb/host

- LibUSB Asynchronous I/O:
  "The asynchronous API is designed to allow you to execute multiple transfer
  operations in parallel without blocking your application."
  Source: libusb.sourceforge.net/api‑1.0/group__asyncio.html

- Stevens, W. R., & Rago, S. A. (2013). Advanced Programming in the UNIX
  Environment (3rd ed.). Addison‑Wesley. ISBN 978‑0‑321‑63773‑4.
  Chapter 3, File I/O: "File descriptors are normally small non‑negative
  integers that the kernel uses to identify the files being accessed by a
  particular process."

- POSIX Threads (pthreads) – the use of std::thread relies on the underlying
  pthread implementation, which is the standard for multithreading on UNIX‑like
  systems (IEEE Std 1003.1‑2017).

- JNI Specification: "JNI is a native programming interface. It allows Java code
  that runs inside a Java Virtual Machine (JVM) to interoperate with applications
  and libraries written in other languages."
  Source: docs.oracle.com/javase/8/docs/technotes/guides/jni/

- Contributor Covenant Code of Conduct, version 2.1:
  "We as members, contributors, and leaders pledge to make participation in our
  community a harassment‑free experience for everyone."
  Source: www.contributor‑covenant.org/version/2/1/code_of_conduct/

- GNU General Public License v3.0:
  "This program is free software: you can redistribute it and/or modify it under
  the terms of the GNU General Public License as published by the Free Software
  Foundation, either version 3 of the License, or (at your option) any later
  version."
  Source: www.gnu.org/licenses/gpl-3.0.en.html

-------------------------------------------------------------------------------
14. REFERENCES
-------------------------------------------------------------------------------

- Quad RF project: crowdsupply.com (product page)
- Android USB Host: developer.android.com/guide/topics/connectivity/usb/host
- LibUSB: libusb.info
- GNU Radio: gnuradio.org
- JNI Specification: docs.oracle.com/javase/8/docs/technotes/guides/jni/
- Contributor Covenant: www.contributor‑covenant.org
- GNU GPL v3: www.gnu.org/licenses/gpl-3.0.en.html
- PySDR – A Guide to SDR and DSP using Python: pysdr.org[reference:13]
