package com.ast.bioshockios;

import android.view.InputDevice;

import java.util.Locale;

/**
 * Tells real game controllers and keyboards apart from built-in pseudo input
 * devices. Many phones expose their fingerprint sensor (and similar sensors)
 * as a uinput device that claims every key code, so Android classifies it as
 * a gamepad. Trusting those flags would hide the touch controls on such phones.
 */
final class InputDevices {
    private InputDevices() {}

    private static final String[] PSEUDO_DEVICE_NAMES = {
            "uinput", "fingerprint", "fpc", "goodix", "gf_input", "gf3", "gf5", "gf9",
            "silead", "egis", "etxxx", "elan_fp", "elanfp", "chipone", "sunwave",
            "synaptics_fp", "qbt", "fp_input", "fp-keys", "fp_keys", "focal_fp",
            "novatek_fp", "betterlife", "microarray", "cdfinger", "jiiov",
    };

    static boolean isPseudoDevice(InputDevice device) {
        if (device == null) return true;
        if (device.isVirtual()) return true;
        final String name = device.getName() == null ? "" : device.getName().toLowerCase(Locale.ROOT);
        for (String pattern : PSEUDO_DEVICE_NAMES) {
            if (name.contains(pattern)) return true;
        }
        return false;
    }

    static boolean isControllerSource(int source) {
        return (source & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD ||
                (source & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK;
    }

    static boolean isController(InputDevice device) {
        return device != null && isControllerSource(device.getSources()) && !isPseudoDevice(device);
    }
}
