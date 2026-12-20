#include "InputController.h"
#include <windows.h>
#include <algorithm>
#include <cmath>

namespace mirrorx {
bool ApplyRemoteInput(const InputPacket& p) {
    INPUT input{};
    switch (p.kind) {
    case 0: {
        if (!std::isfinite(p.x) || !std::isfinite(p.y)) return false;
        const LONG x = static_cast<LONG>(std::clamp(p.x, 0.0f, 1.0f) * 65535.0f);
        const LONG y = static_cast<LONG>(std::clamp(p.y, 0.0f, 1.0f) * 65535.0f);
        input.type = INPUT_MOUSE;
        input.mi.dx = x;
        input.mi.dy = y;
        input.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
        break;
    }
    case 1:
        if ((p.code != 1 && p.code != 2) || (p.action != 0 && p.action != 1)) return false;
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = p.code == 1
            ? (p.action ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP)
            : (p.action ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP);
        break;
    case 2:
        if (p.code < -1200 || p.code > 1200 || p.code == 0) return false;
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = MOUSEEVENTF_WHEEL;
        input.mi.mouseData = static_cast<DWORD>(p.code);
        break;
    case 3:
        if (p.code < 1 || p.code > 255 || (p.action != 0 && p.action != 1)) return false;
        input.type = INPUT_KEYBOARD;
        input.ki.wVk = static_cast<WORD>(p.code);
        const bool extended = p.code == 0x21 || p.code == 0x22 || p.code == 0x23 ||
            p.code == 0x24 || p.code == 0x25 || p.code == 0x26 ||
            p.code == 0x27 || p.code == 0x28 || p.code == 0x2D ||
            p.code == 0x2E || p.code == 0x5B || p.code == 0x5C;
        input.ki.dwFlags = (p.action ? 0 : KEYEVENTF_KEYUP) |
            (extended ? KEYEVENTF_EXTENDEDKEY : 0);
        break;
    default:
        return false;
    }
    return SendInput(1, &input, sizeof(INPUT)) == 1;
}
}
