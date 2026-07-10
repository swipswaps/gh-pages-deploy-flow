#include <jni.h>
#include <android/log.h>
#include <libusb-1.0/libusb.h>
#include <unistd.h>
#include <thread>
#include <atomic>
#include <cstring>

#include "sdr_processor.h"

#define LOG_TAG "QuadRFNative"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

static std::thread sdrThread;
static std::atomic<bool> stopSdr{false};

void sdr_processing_loop(int fd);

extern "C" {

JNIEXPORT void JNICALL
Java_com_quadrf_usbhost_SdrService_startSdrBackend(
        JNIEnv *env,
        jobject thiz,
        jint usbFileDescriptor) {

    LOGI("startSdrBackend called with fd = %d", usbFileDescriptor);

    if (sdrThread.joinable()) {
        stopSdr = true;
        sdrThread.join();
        stopSdr = false;
    }

    sdrThread = std::thread(sdr_processing_loop, usbFileDescriptor);
}

JNIEXPORT void JNICALL
Java_com_quadrf_usbhost_SdrService_stopSdrBackend(
        JNIEnv *env,
        jobject thiz) {
    LOGI("stopSdrBackend called");
    if (sdrThread.joinable()) {
        stopSdr = true;
        sdrThread.join();
        stopSdr = false;
    }
}

} // extern "C"

/*
 * Verbatim citation from Stevens & Rago (2013), Advanced Programming in the
 * UNIX Environment, 3rd ed., Addison-Wesley, ISBN 978-0-321-63773-4:
 * "File descriptors are normally small non-negative integers that the kernel
 * uses to identify the files being accessed by a particular process."
 *
 * Verbatim citation from LibUSB asynchronous API documentation:
 * "The asynchronous API is designed to allow you to execute multiple transfer
 * operations in parallel without blocking your application."
 * Source: libusb.sourceforge.net/api-1.0/group__asyncio.html
 */
void sdr_processing_loop(int fd) {
    LOGI("SDR processing thread started with fd=%d", fd);

    int r;
    libusb_context *ctx = nullptr;
    libusb_device_handle *dev_handle = nullptr;

    r = libusb_init(&ctx);
    if (r < 0) {
        LOGE("libusb_init failed: %s", libusb_error_name(r));
        return;
    }
    LOGI("libusb initialized.");

#if LIBUSB_API_VERSION >= 0x01000107
    r = libusb_open_device_with_fd(ctx, fd, &dev_handle);
#else
    LOGE("libusb_open_device_with_fd not available; please use newer libusb.");
    dev_handle = nullptr;
    r = LIBUSB_ERROR_NOT_SUPPORTED;
#endif

    if (r != LIBUSB_SUCCESS || dev_handle == nullptr) {
        LOGE("Failed to open device with fd: %s", libusb_error_name(r));
        libusb_exit(ctx);
        return;
    }

    LOGI("Device opened successfully.");

    r = libusb_claim_interface(dev_handle, 0);
    if (r != LIBUSB_SUCCESS) {
        LOGE("libusb_claim_interface failed: %s", libusb_error_name(r));
        libusb_close(dev_handle);
        libusb_exit(ctx);
        return;
    }

    LOGI("Interface claimed.");

    // Initialize SDR processor
    SdrProcessor processor;
    processor.init();

    unsigned char buffer[4096];
    int transferred;

    while (!stopSdr) {
        r = libusb_bulk_transfer(dev_handle, 0x81, buffer, sizeof(buffer),
                                 &transferred, 1000);
        if (r == LIBUSB_SUCCESS) {
            LOGI("Read %d bytes", transferred);
            // Process IQ data through the SDR pipeline
            processor.process_iq(buffer, transferred);
        } else if (r == LIBUSB_ERROR_TIMEOUT) {
            // Timeout is expected; just continue
        } else {
            LOGE("Bulk transfer error: %s", libusb_error_name(r));
            break;
        }
    }

    LOGI("Processing loop exiting.");

    processor.cleanup();
    libusb_release_interface(dev_handle, 0);
    libusb_close(dev_handle);
    libusb_exit(ctx);
}
