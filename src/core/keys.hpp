#pragma once

#ifdef _WIN32
// Converts scan codes with bit 8 set on extended keys to LWJGL 2 key codes
inline int lwjglKey(int code) {
    switch (code) {
        // Windows marks the extended bit of these three the other way round
        case 0x045: return 197;
        case 0x145: return 69;
        case 0x136: return 54;
        default: return (code & 0x7f) | (code & 0x100 ? 0x80 : 0);
    }
}
#else
// Converts evdev codes to LWJGL 2 key codes. They match up to 88
inline int lwjglKey(int code) {
    if (code > 0 && code <= 88) return code;
    switch (code) {
        case 96: return 156;
        case 97: return 157;
        case 98: return 181;
        case 100: return 184;
        case 102: return 199;
        case 103: return 200;
        case 104: return 201;
        case 105: return 203;
        case 106: return 205;
        case 107: return 207;
        case 108: return 208;
        case 109: return 209;
        case 110: return 210;
        case 111: return 211;
        default: return 0;
    }
}
#endif

// Converts the native scan code of a Qt key event
inline int lwjglKeyFromEvent(unsigned scanCode) {
#ifdef _WIN32
    return lwjglKey(static_cast<int>(scanCode));
#else
    // X key codes are evdev codes plus 8
    return lwjglKey(static_cast<int>(scanCode) - 8);
#endif
}
