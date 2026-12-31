// SPDX-License-Identifier: GPL-2.0-or-later
// Português, inglês ou espanhol conforme o idioma do Windows; os demais ficam em inglês.
#pragma once
#include <windows.h>

namespace zosma {
inline int detectLanguage() {
    switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
        case LANG_PORTUGUESE: return 0;
        case LANG_SPANISH: return 2;
        default: return 1;
    }
}
// 0 português, 1 inglês, 2 espanhol. Os testes das telas trocam este valor.
inline int language = detectLanguage();
// Textos em UTF-8.
inline const char* tr(const char* pt, const char* en, const char* es) {
    return language == 0 ? pt : language == 2 ? es : en;
}
}
