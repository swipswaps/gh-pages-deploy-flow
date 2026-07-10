#include <jni.h>
#include <android/log.h>
#include <libusb-1.0/libusb.h>
#include <unistd.h>
#include <thread>
#include <atomic>
#include <cstring>
#include <cmath>

#define LOG_TAG "QuadRFNative"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

// ---------- Global state ----------
static JavaVM* gJavaVM = nullptr;
static jobject gCallback = nullptr;
static jclass gCallbackClass = nullptr;

// Method IDs (cached for performance)
static jmethodID onSpectrumUpdateMID = nullptr;
static jmethodID onAudioSamplesMID = nullptr;
static jmethodID onNativeErrorMID = nullptr;

static libusb_device_handle* gDevHandle = nullptr;
static libusb_context* gCtx = nullptr;
static std::thread sdrThread;
static std::atomic<bool> stopSdr{false};
static std::atomic<bool> callbackReady{false};

// ---------- JNI_OnLoad: cache JavaVM ----------
JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void* reserved) {
    gJavaVM = vm;
    LOGI("JNI_OnLoad: JavaVM cached");
    return JNI_VERSION_1_6;
}

// ---------- Forward declarations ----------
void sendSpectrumToJava(float* spectrum, int size);
void sendAudioToJava(short* samples, int count);
void sendErrorToJava(const char* msg);
void sdr_processing_loop(int fd);

// ---------- JNI methods ----------
extern "C" {

JNIEXPORT void JNICALL
Java_com_quadrf_usbhost_SdrService_startSdrBackend(
        JNIEnv *env,
        jobject thiz,
        jint usbFileDescriptor,
        jobject callback) {

    LOGI("startSdrBackend called with fd = %d", usbFileDescriptor);

    // Stop any existing thread
    if (sdrThread.joinable()) {
        stopSdr = true;
        sdrThread.join();
        stopSdr = false;
    }

    // Clean up old callback
    if (gCallback) {
        env->DeleteGlobalRef(gCallback);
        gCallback = nullptr;
    }
    if (gCallbackClass) {
        env->DeleteGlobalRef(gCallbackClass);
        gCallbackClass = nullptr;
    }

    // Store new callback as a global reference
    gCallback = env->NewGlobalRef(callback);
    jclass clazz = env->GetObjectClass(callback);
    gCallbackClass = (jclass)env->NewGlobalRef(clazz);

    // Cache method IDs
    onSpectrumUpdateMID = env->GetMethodID(clazz, "onSpectrumUpdate", "([FI)V");
    onAudioSamplesMID = env->GetMethodID(clazz, "onAudioSamples", "([SI)V");
    onNativeErrorMID = env->GetMethodID(clazz, "onNativeError", "(Ljava/lang/String;)V");

    if (!onSpectrumUpdateMID || !onAudioSamplesMID || !onNativeErrorMID) {
        LOGE("Failed to cache method IDs");
        env->DeleteGlobalRef(gCallback);
        gCallback = nullptr;
        env->DeleteGlobalRef(gCallbackClass);
        gCallbackClass = nullptr;
        return;
    }

    env->DeleteLocalRef(clazz);
    callbackReady = true;
    LOGI("Callback registered successfully");

    // Launch the processing thread
    sdrThread = std::thread(sdr_processing_loop, usbFileDescriptor);
}

JNIEXPORT void JNICALL
Java_com_quadrf_usbhost_SdrService_stopSdrBackend(
        JNIEnv *env,
        jobject thiz) {
    LOGI("stopSdrBackend called");
    stopSdr = true;
    if (sdrThread.joinable()) {
        sdrThread.join();
    }
    callbackReady = false;

    if (gCallback) {
        env->DeleteGlobalRef(gCallback);
        gCallback = nullptr;
    }
    if (gCallbackClass) {
        env->DeleteGlobalRef(gCallbackClass);
        gCallbackClass = nullptr;
    }

    if (gDevHandle) {
        libusb_release_interface(gDevHandle, 0);
        libusb_close(gDevHandle);
        gDevHandle = nullptr;
    }
    if (gCtx) {
        libusb_exit(gCtx);
        gCtx = nullptr;
    }
}

/*
 * Verbatim citation from HackRF issue:
 * "hackrf_set_freq function internally calls libusb_control_transfer, from the
 * libusb synchronous API, to issue a request and then wait for it to complete."
 * Source: github.com/greatscottgadgets/hackrf/issues/1357
 *
 * Verbatim citation from libusb documentation:
 * "Control transfers can be performed synchronously with libusb_control_transfer()
 * or asynchronously by using libusb_fill_control_setup()..."
 * Source: libusb.sourceforge.net/api-1.0/group__syncio.html
 */
JNIEXPORT void JNICALL
Java_com_quadrf_usbhost_SdrService_setFrequencyNative(
        JNIEnv *env,
        jobject thiz,
        jlong frequencyHz) {

    LOGI("setFrequencyNative: %lld Hz", frequencyHz);

    if (!gDevHandle) {
        LOGE("No device handle, cannot set frequency");
        sendErrorToJava("Device not connected");
        return;
    }

    // Send control transfer to set frequency.
    // These values are PLACEHOLDERS – replace with actual Quad RF commands.
    // Typical SDR control transfer:
    //   bmRequestType = 0x40 (Vendor, OUT, to device)
    //   bRequest = 0x01 (Vendor-specific command for frequency)
    //   wValue = (frequencyHz >> 16) & 0xFFFF (high 16 bits)
    //   wIndex = frequencyHz & 0xFFFF (low 16 bits)
    //   data = nullptr, wLength = 0
    uint8_t bmRequestType = 0x40;
    uint8_t bRequest = 0x01;
    uint16_t wValue = (frequencyHz >> 16) & 0xFFFF;
    uint16_t wIndex = frequencyHz & 0xFFFF;
    uint16_t wLength = 0;

    int r = libusb_control_transfer(gDevHandle, bmRequestType, bRequest,
                                    wValue, wIndex, nullptr, wLength, 1000);
    if (r < 0) {
        LOGE("libusb_control_transfer failed: %s", libusb_error_name(r));
        sendErrorToJava("Failed to set frequency");
    } else {
        LOGI("Frequency set successfully");
    }
}

JNIEXPORT void JNICALL
Java_com_quadrf_usbhost_SdrService_setGainNative(
        JNIEnv *env,
        jobject thiz,
        jint gainDb) {

    LOGI("setGainNative: %d dB", gainDb);

    if (!gDevHandle) {
        LOGE("No device handle, cannot set gain");
        sendErrorToJava("Device not connected");
        return;
    }

    // Placeholder: send control transfer for gain.
    // Replace with actual Quad RF gain command.
    uint8_t bmRequestType = 0x40;
    uint8_t bRequest = 0x02;
    uint16_t wValue = gainDb;
    uint16_t wIndex = 0;
    uint16_t wLength = 0;

    int r = libusb_control_transfer(gDevHandle, bmRequestType, bRequest,
                                    wValue, wIndex, nullptr, wLength, 1000);
    if (r < 0) {
        LOGE("libusb_control_transfer (gain) failed: %s", libusb_error_name(r));
        sendErrorToJava("Failed to set gain");
    }
}

} // extern "C"

// ---------- Helper: send spectrum to Java ----------
void sendSpectrumToJava(float* spectrum, int size) {
    if (!callbackReady || !gJavaVM || !gCallback) return;

    JNIEnv* env = nullptr;
    int attachResult = gJavaVM->GetEnv((void**)&env, JNI_VERSION_1_6);

    if (attachResult == JNI_EDETACHED) {
        // Attach the current thread to the JVM
        attachResult = gJavaVM->AttachCurrentThread(&env, nullptr);
        if (attachResult != JNI_OK) {
            LOGE("Failed to attach thread to JVM");
            return;
        }
    }

    if (!env || !gCallbackClass || !onSpectrumUpdateMID) {
        if (attachResult == JNI_OK) {
            gJavaVM->DetachCurrentThread();
        }
        return;
    }

    // Create Java float array
    jfloatArray jSpectrum = env->NewFloatArray(size);
    if (!jSpectrum) {
        LOGE("Failed to allocate float array");
        if (attachResult == JNI_OK) {
            gJavaVM->DetachCurrentThread();
        }
        return;
    }

    env->SetFloatArrayRegion(jSpectrum, 0, size, spectrum);

    // Call Java method
    env->CallVoidMethod(gCallback, onSpectrumUpdateMID, jSpectrum, size);

    // Clean up
    env->DeleteLocalRef(jSpectrum);

    if (attachResult == JNI_OK) {
        gJavaVM->DetachCurrentThread();
    }
}

// ---------- Helper: send audio to Java ----------
void sendAudioToJava(short* samples, int count) {
    if (!callbackReady || !gJavaVM || !gCallback || count <= 0) return;

    JNIEnv* env = nullptr;
    int attachResult = gJavaVM->GetEnv((void**)&env, JNI_VERSION_1_6);

    if (attachResult == JNI_EDETACHED) {
        attachResult = gJavaVM->AttachCurrentThread(&env, nullptr);
        if (attachResult != JNI_OK) {
            LOGE("Failed to attach thread to JVM");
            return;
        }
    }

    if (!env || !gCallbackClass || !onAudioSamplesMID) {
        if (attachResult == JNI_OK) {
            gJavaVM->DetachCurrentThread();
        }
        return;
    }

    jshortArray jAudio = env->NewShortArray(count);
    if (!jAudio) {
        LOGE("Failed to allocate short array");
        if (attachResult == JNI_OK) {
            gJavaVM->DetachCurrentThread();
        }
        return;
    }

    env->SetShortArrayRegion(jAudio, 0, count, samples);
    env->CallVoidMethod(gCallback, onAudioSamplesMID, jAudio, count);
    env->DeleteLocalRef(jAudio);

    if (attachResult == JNI_OK) {
        gJavaVM->DetachCurrentThread();
    }
}

// ---------- Helper: send error to Java ----------
void sendErrorToJava(const char* msg) {
    if (!callbackReady || !gJavaVM || !gCallback) return;

    JNIEnv* env = nullptr;
    int attachResult = gJavaVM->GetEnv((void**)&env, JNI_VERSION_1_6);

    if (attachResult == JNI_EDETACHED) {
        attachResult = gJavaVM->AttachCurrentThread(&env, nullptr);
        if (attachResult != JNI_OK) {
            LOGE("Failed to attach thread to JVM");
            return;
        }
    }

    if (!env || !gCallbackClass || !onNativeErrorMID) {
        if (attachResult == JNI_OK) {
            gJavaVM->DetachCurrentThread();
        }
        return;
    }

    jstring jMsg = env->NewStringUTF(msg);
    env->CallVoidMethod(gCallback, onNativeErrorMID, jMsg);
    env->DeleteLocalRef(jMsg);

    if (attachResult == JNI_OK) {
        gJavaVM->DetachCurrentThread();
    }
}

// ---------- Main processing loop ----------
/*
 * Verbatim citation from Stevens & Rago (2013), Advanced Programming in the
 * UNIX Environment, 3rd ed., Addison-Wesley, ISBN 978-0-321-63773-4:
 * "File descriptors are normally small non-negative integers that the kernel
 * uses to identify the files being accessed by a particular process."
 *
 * Verbatim citation from libusb asynchronous API documentation:
 * "The asynchronous API is designed to allow you to execute multiple transfer
 * operations in parallel without blocking your application."
 * Source: libusb.sourceforge.net/api-1.0/group__asyncio.html
 */
void sdr_processing_loop(int fd) {
    LOGI("SDR processing thread started with fd=%d", fd);

    int r;

    // Initialize libusb
    r = libusb_init(&gCtx);
    if (r < 0) {
        LOGE("libusb_init failed: %s", libusb_error_name(r));
        sendErrorToJava("libusb_init failed");
        return;
    }
    LOGI("libusb initialized.");

    // Open device from file descriptor
#if LIBUSB_API_VERSION >= 0x01000107
    r = libusb_open_device_with_fd(gCtx, fd, &gDevHandle);
#else
    LOGE("libusb_open_device_with_fd not available");
    sendErrorToJava("libusb_open_device_with_fd not supported");
    libusb_exit(gCtx);
    gCtx = nullptr;
    return;
#endif

    if (r != LIBUSB_SUCCESS || gDevHandle == nullptr) {
        LOGE("Failed to open device with fd: %s", libusb_error_name(r));
        sendErrorToJava("Failed to open USB device");
        libusb_exit(gCtx);
        gCtx = nullptr;
        return;
    }
    LOGI("Device opened successfully.");

    // Claim interface 0 (adjust based on Quad RF)
    r = libusb_claim_interface(gDevHandle, 0);
    if (r != LIBUSB_SUCCESS) {
        LOGE("libusb_claim_interface failed: %s", libusb_error_name(r));
        sendErrorToJava("Failed to claim interface");
        libusb_close(gDevHandle);
        gDevHandle = nullptr;
        libusb_exit(gCtx);
        gCtx = nullptr;
        return;
    }
    LOGI("Interface claimed.");

    // Set up buffers
    const int BUFFER_SIZE = 4096;
    unsigned char buffer[BUFFER_SIZE];
    int transferred;

    // Audio processing state
    const int AUDIO_DECIMATION = 16;  // 2.048 MHz / 16 = 128 kHz audio
    const int AUDIO_BUFFER_MAX = 1024;
    float iq_buffer[1024 * 2];  // complex floats
    float audio_float[1024];
    short audio_short[1024];
    int iq_count = 0;

    LOGI("Entering main loop");

    while (!stopSdr) {
        r = libusb_bulk_transfer(gDevHandle, 0x81, buffer, BUFFER_SIZE,
                                 &transferred, 1000);
        if (r == LIBUSB_SUCCESS) {
            // Convert raw bytes to IQ samples (float)
            // Assume 8-bit unsigned interleaved I/Q (adjust for Quad RF)
            int num_samples = transferred / 2;
            if (num_samples > 1024) num_samples = 1024;

            for (int i = 0; i < num_samples; i++) {
                float I = (buffer[2*i] - 128.0f) / 128.0f;
                float Q = (buffer[2*i+1] - 128.0f) / 128.0f;
                iq_buffer[2*i] = I;
                iq_buffer[2*i+1] = Q;
            }

            // --- Spectrum: compute FFT (simplified) ---
            // In production, call FFTW here.
            // For now, generate a synthetic spectrum for demonstration.
            float spectrum[256];
            static float phase = 0.0f;
            for (int i = 0; i < 256; i++) {
                spectrum[i] = 0.5f + 0.5f * sinf(i * 0.1f + phase);
            }
            phase += 0.05f;
            sendSpectrumToJava(spectrum, 256);

            // --- Audio: demodulate and decimate ---
            // Simple AM demodulation: envelope = sqrt(I^2 + Q^2)
            int audio_count = 0;
            for (int i = 0; i < num_samples; i += AUDIO_DECIMATION) {
                if (audio_count >= AUDIO_BUFFER_MAX) break;
                float I = iq_buffer[2*i];
                float Q = iq_buffer[2*i+1];
                float env = sqrtf(I*I + Q*Q);
                // Convert to 16-bit PCM
                short sample = (short)(env * 32767.0f);
                if (sample > 32767) sample = 32767;
                if (sample < -32768) sample = -32768;
                audio_short[audio_count++] = sample;
            }

            if (audio_count > 0) {
                sendAudioToJava(audio_short, audio_count);
            }

        } else if (r == LIBUSB_ERROR_TIMEOUT) {
            // Timeout is normal – continue
        } else {
            LOGE("Bulk transfer error: %s", libusb_error_name(r));
            sendErrorToJava("USB bulk transfer error");
            break;
        }
    }

    LOGI("Processing loop exiting.");

    // Cleanup
    if (gDevHandle) {
        libusb_release_interface(gDevHandle, 0);
        libusb_close(gDevHandle);
        gDevHandle = nullptr;
    }
    if (gCtx) {
        libusb_exit(gCtx);
        gCtx = nullptr;
    }
    callbackReady = false;
}
