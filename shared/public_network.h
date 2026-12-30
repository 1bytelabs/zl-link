// SPDX-License-Identifier: GPL-2.0-or-later
// Quando sugerir ao usuário que a rede "Pública" do Windows pode estar barrando o envio.
#pragma once
#include <windows.h>
#include <netlistmgr.h>
#include "i18n.h"

namespace zosma {
// Vale a rede com acesso à internet; sem nenhuma assim, qualquer rede conectada.
// Na dúvida responde "não", para não assustar quem está funcionando.
inline bool windowsNetworkIsPublic() {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool internetFound = false, internetPublic = false, anyPublic = false;
    INetworkListManager* manager = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(NetworkListManager), nullptr, CLSCTX_ALL,
                                   __uuidof(INetworkListManager), reinterpret_cast<void**>(&manager)))) {
        IEnumNetworks* networks = nullptr;
        if (SUCCEEDED(manager->GetNetworks(NLM_ENUM_NETWORK_CONNECTED, &networks))) {
            INetwork* network = nullptr;
            while (networks->Next(1, &network, nullptr) == S_OK) {
                NLM_NETWORK_CATEGORY category {};
                VARIANT_BOOL internet = VARIANT_FALSE;
                if (SUCCEEDED(network->GetCategory(&category))) {
                    const bool open = category == NLM_NETWORK_CATEGORY_PUBLIC;
                    anyPublic = anyPublic || open;
                    if (SUCCEEDED(network->get_IsConnectedToInternet(&internet)) && internet == VARIANT_TRUE) {
                        internetFound = true;
                        internetPublic = internetPublic || open;
                    }
                }
                network->Release();
            }
            networks->Release();
        }
        manager->Release();
    }
    if (SUCCEEDED(com)) CoUninitialize();
    return internetFound ? internetPublic : anyPublic;
}

// Os testes das telas trocam estes dois.
inline bool (*publicNetworkCheck)() = &windowsNetworkIsPublic;
inline ULONGLONG publicHintDelayMs = 15000;

// Mostra a dica depois de um tempo enviando, sem ninguém recebendo, em rede pública.
class PublicNetworkHint {
public:
    bool update(bool waiting) {
        if (!waiting) { since = 0; return false; }
        const ULONGLONG now = GetTickCount64();
        if (since == 0) { since = now; checked = 0; }
        if (now - since < publicHintDelayMs) return false;
        if (checked == 0 || now - checked >= 3000) { checked = now; open = publicNetworkCheck(); }
        return open;
    }
private:
    ULONGLONG since = 0, checked = 0;
    bool open = false;
};

inline const char* publicNetworkExplanation() {
    return tr(
        "Sua rede está marcada como Pública. Por segurança, o ZL Link só libera o envio em redes privadas, "
        "para que desconhecidos não recebam o seu conteúdo.\n\n"
        "Se você conhece e confia nesta rede, mude para Rede privada.",
        "Your network is set to Public. For security, ZL Link only allows sending on private networks, "
        "so strangers cannot receive your content.\n\n"
        "If you know and trust this network, change it to Private network.",
        "Su red está marcada como Pública. Por seguridad, ZL Link solo permite enviar en redes privadas, "
        "para que desconocidos no reciban su contenido.\n\n"
        "Si conoce esta red y confía en ella, cámbiela a Red privada.");
}
}
