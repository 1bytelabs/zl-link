// SPDX-License-Identifier: GPL-2.0-or-later
// ZL Link para OBS: fonte que recebe, filtro que envia uma fonte e envio da saída principal.
#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/platform.h>
#include "ndi_audio.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <memory>
#include <thread>
#include <vector>

OBS_DECLARE_MODULE()
MODULE_EXPORT const char* obs_module_name(void) { return "ZL Link"; }
MODULE_EXPORT const char* obs_module_description(void) { return "Áudio entre computadores pela rede local."; }
MODULE_EXPORT const char* obs_module_author(void) { return "1Byte Labs"; }

namespace {
int obsRate() {
    obs_audio_info info{};
    return obs_get_audio_info(&info) ? static_cast<int>(info.samples_per_sec) : 48000;
}
float gainFrom(obs_data_t* settings) {
    const double db = obs_data_get_double(settings, "gain_db");
    return static_cast<float>(std::isfinite(db) ? std::clamp(db, -60.0, 6.0) : 0.0);
}
void addAbout(obs_properties_t* props) {
    obs_properties_add_text(props, "about", "ZL Link " ZL_VERSION " · um produto 1Byte Labs", OBS_TEXT_INFO);
    auto* site = obs_properties_add_button(props, "website", "1bytelabs.com.br", nullptr);
    obs_property_button_set_type(site, OBS_BUTTON_URL);
    static char url[] = "https://1bytelabs.com.br";
    obs_property_button_set_url(site, url);
}
void addChannel(obs_properties_t* props) {
    auto* list = obs_properties_add_list(props, "channel", "Enviar como", OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    for (int i = 1; i <= 16; ++i) {
        char name[16];
        std::snprintf(name, sizeof(name), "ZL Link %02d", i);
        obs_property_list_add_int(list, name, i);
    }
    obs_properties_add_float_slider(props, "gain_db", "Volume enviado (dB)", -60.0, 6.0, 0.1);
}

struct Sender {
    zosma::NdiAudio audio;
    Sender() {
        audio.prepare(obsRate());
        audio.processing = true;
        audio.start();
    }
    void apply(obs_data_t* settings, bool on) {
        audio.slot = std::clamp(static_cast<int>(obs_data_get_int(settings, "channel")), 1, 16);
        audio.sendDb = gainFrom(settings);
        audio.enabled = on;
    }
    void push(const uint8_t* const* data, uint32_t frames) {
        if (!audio.enabled.load(std::memory_order_relaxed) || !data[0]) return;
        const auto* left = reinterpret_cast<const float*>(data[0]);
        const auto* right = data[1] ? reinterpret_cast<const float*>(data[1]) : left;
        if (!audio.queue.push(left, right, frames)) audio.dropped.fetch_add(frames);
    }
};

// ---- Filtro: envia o áudio de uma fonte sem alterá-lo ----
void* filterCreate(obs_data_t* settings, obs_source_t*) {
    auto* sender = new Sender;
    sender->apply(settings, true);
    return sender;
}
void filterDestroy(void* data) { delete static_cast<Sender*>(data); }
void filterUpdate(void* data, obs_data_t* settings) { static_cast<Sender*>(data)->apply(settings, true); }
obs_audio_data* filterAudio(void* data, obs_audio_data* frame) {
    static_cast<Sender*>(data)->push(frame->data, frame->frames);
    return frame;
}
obs_properties_t* filterProperties(void*) {
    auto* props = obs_properties_create();
    addChannel(props);
    addAbout(props);
    return props;
}
void sendDefaults(obs_data_t* settings) {
    obs_data_set_default_int(settings, "channel", 1);
    obs_data_set_default_double(settings, "gain_db", 0.0);
}

// ---- Saída principal: o áudio mixado (faixa 1), ligado no menu Ferramentas ----
std::unique_ptr<Sender> mainSender;
obs_source_t* mainSettingsSource = nullptr;

void mainAudio(void*, size_t, audio_data* frame) {
    if (mainSender) mainSender->push(frame->data, frame->frames);
}
void stopMainOutput() {
    if (!mainSender) return;
    obs_remove_raw_audio_callback(0, mainAudio, nullptr);
    mainSender.reset();
}
void applyMainOutput(obs_data_t* settings) {
    if (!obs_data_get_bool(settings, "enabled")) { stopMainOutput(); return; }
    if (!mainSender) {
        mainSender = std::make_unique<Sender>();
        mainSender->apply(settings, true);
        audio_convert_info convert{};
        convert.samples_per_sec = static_cast<uint32_t>(obsRate());
        convert.format = AUDIO_FORMAT_FLOAT_PLANAR;
        convert.speakers = SPEAKERS_STEREO;
        obs_add_raw_audio_callback(0, &convert, mainAudio, nullptr);
    } else mainSender->apply(settings, true);
}
void saveMainOutput(obs_data_t* settings) {
    char* folder = obs_module_config_path("");
    char* file = obs_module_config_path("output.json");
    if (folder && file) {
        os_mkdirs(folder);
        obs_data_save_json(settings, file);
    }
    bfree(folder);
    bfree(file);
}
// O OBS desenha a janela de propriedades desta fonte oculta: é a tela do menu Ferramentas.
void* mainCreate(obs_data_t* settings, obs_source_t*) {
    applyMainOutput(settings);
    static int marker;
    return &marker;
}
void mainDestroy(void*) { stopMainOutput(); }
void mainUpdate(void*, obs_data_t* settings) {
    applyMainOutput(settings);
    saveMainOutput(settings);
}
void mainDefaults(obs_data_t* settings) {
    sendDefaults(settings);
    obs_data_set_default_bool(settings, "enabled", false);
}
obs_properties_t* mainProperties(void*) {
    auto* props = obs_properties_create();
    obs_properties_add_bool(props, "enabled", "Enviar a saída principal (áudio mixado)");
    addChannel(props);
    addAbout(props);
    return props;
}
void createMainSettings() {
    if (mainSettingsSource) return;
    char* file = obs_module_config_path("output.json");
    obs_data_t* settings = file && os_file_exists(file) ? obs_data_create_from_json_file(file) : nullptr;
    bfree(file);
    mainSettingsSource = obs_source_create_private("zl_link_output", "ZL Link - envio", settings);
    obs_data_release(settings);
}
void releaseMainSettings() {
    stopMainOutput();
    obs_source_release(mainSettingsSource);
    mainSettingsSource = nullptr;
}
void frontendEvent(obs_frontend_event event, void*) {
    if (event == OBS_FRONTEND_EVENT_FINISHED_LOADING) createMainSettings();
    else if (event == OBS_FRONTEND_EVENT_EXIT) releaseMainSettings();
}
void openMainSettings(void*) {
    createMainSettings();
    obs_frontend_open_source_properties(mainSettingsSource);
}

// ---- Fonte: recebe ----
struct Source {
    obs_source_t* source;
    zosma::NdiAudio audio;
    std::atomic_bool stopping { false };
    std::thread output;
    int rate;
    explicit Source(obs_source_t* value) : source(value), rate(obsRate()) {
        audio.prepare(rate);
        audio.receiveMode = true;
        audio.receiveBlock = rate / 100;
        audio.enabled = true;
    }
    ~Source() {
        stopping = true;
        if (output.joinable()) output.join();
        audio.processing = false;
        audio.stop();
    }
    void update(obs_data_t* settings) {
        audio.selectSource(obs_data_get_string(settings, "ndi_source"));
        audio.sendDb = gainFrom(settings);
    }
    void start() {
        audio.start();
        output = std::thread([this] {
            const int count = rate / 100;
            std::vector<float> left(count), right(count);
            bool primed = false;
            uint64_t deadline = os_gettime_ns();
            while (!stopping.load()) {
                const bool active = obs_source_active(source);
                audio.processing = active;
                const auto epoch = audio.receiveEpoch.load();
                const auto target = zosma::receiveTarget(count, rate);
                if (!active || audio.receiveQueue.available() > target + static_cast<std::size_t>(rate / 4)) {
                    audio.receiveQueue.discard();
                    primed = false;
                }
                if (active) {
                    if (!primed && audio.receiveQueue.available() >= target) primed = true;
                    const bool copied = primed && audio.receiveQueue.pop(left.data(), right.data(), count, epoch);
                    if (!copied) {
                        primed = false;
                        std::fill(left.begin(), left.end(), 0.f);
                        std::fill(right.begin(), right.end(), 0.f);
                    }
                    obs_source_audio frame {};
                    frame.data[0] = reinterpret_cast<const uint8_t*>(left.data());
                    frame.data[1] = reinterpret_cast<const uint8_t*>(right.data());
                    frame.frames = count;
                    frame.speakers = SPEAKERS_STEREO;
                    frame.format = AUDIO_FORMAT_FLOAT_PLANAR;
                    frame.samples_per_sec = rate;
                    frame.timestamp = deadline; // relógio fixo: não soma a variação do despertar
                    obs_source_output_audio(source, &frame);
                }
                deadline += 10000000ULL;
                const auto now = os_gettime_ns();
                if (now > deadline + 100000000ULL) {
                    deadline = now;
                    audio.receiveQueue.discard();
                    primed = false;
                }
                os_sleepto_ns(deadline);
            }
        });
    }
};
const char* sourceName(void*) { return "ZL Link"; }
void sourceDefaults(obs_data_t* settings) {
    obs_data_set_default_double(settings, "gain_db", 0.0);
    obs_data_set_default_string(settings, "ndi_source", "");
}
void sourceUpdate(void* data, obs_data_t* settings) { static_cast<Source*>(data)->update(settings); }
void* sourceCreate(obs_data_t* settings, obs_source_t* source) {
    auto state = std::make_unique<Source>(source);
    state->update(settings);
    state->start();
    return state.release();
}
void sourceDestroy(void* data) { delete static_cast<Source*>(data); }
void fillSources(obs_property_t* list, Source* state) {
    obs_property_list_clear(list);
    obs_property_list_add_string(list, "Escolha a fonte", "");
    if (!state) return;
    auto names = state->audio.sources();
    const auto selected = state->audio.selectedSource();
    if (!selected.empty() && std::find(names.begin(), names.end(), selected) == names.end()) names.push_back(selected);
    for (const auto& value : names) obs_property_list_add_string(list, value.c_str(), value.c_str());
}
// Só troca os itens da lista e pede o redesenho. Recarregar as propriedades daqui (update_properties)
// destrói o botão enquanto o OBS ainda o está usando e derruba o programa.
bool refreshList(obs_properties_t* props, obs_property_t*, void* data) {
    fillSources(obs_properties_get(props, "ndi_source"), static_cast<Source*>(data));
    return true;
}
obs_properties_t* sourceProperties(void* data) {
    auto* state = static_cast<Source*>(data);
    auto* props = obs_properties_create();
    auto* list = obs_properties_add_list(props, "ndi_source", "Receber de", OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
    fillSources(list, state);
    if (state) obs_properties_add_button2(props, "refresh", "Atualizar lista", refreshList, state);
    obs_properties_add_float_slider(props, "gain_db", "Volume recebido (dB)", -60.0, 6.0, 0.1);
    addAbout(props);
    return props;
}
}

bool obs_module_load(void) {
    obs_source_info source {};
    source.id = "zl_link_source";
    source.type = OBS_SOURCE_TYPE_INPUT;
    source.output_flags = OBS_SOURCE_AUDIO;
    source.get_name = sourceName;
    source.create = sourceCreate;
    source.destroy = sourceDestroy;
    source.update = sourceUpdate;
    source.get_defaults = sourceDefaults;
    source.get_properties = sourceProperties;
    obs_register_source(&source);

    obs_source_info filter {};
    filter.id = "zl_link_filter";
    filter.type = OBS_SOURCE_TYPE_FILTER;
    filter.output_flags = OBS_SOURCE_AUDIO;
    filter.get_name = sourceName;
    filter.create = filterCreate;
    filter.destroy = filterDestroy;
    filter.update = filterUpdate;
    filter.filter_audio = filterAudio;
    filter.get_defaults = sendDefaults;
    filter.get_properties = filterProperties;
    obs_register_source(&filter);

    obs_source_info main {};
    main.id = "zl_link_output";
    main.type = OBS_SOURCE_TYPE_INPUT;
    main.output_flags = OBS_SOURCE_CAP_DISABLED; // não aparece em "Adicionar fonte"
    main.get_name = sourceName;
    main.create = mainCreate;
    main.destroy = mainDestroy;
    main.update = mainUpdate;
    main.get_defaults = mainDefaults;
    main.get_properties = mainProperties;
    obs_register_source(&main);

    obs_frontend_add_tools_menu_item("ZL Link", openMainSettings, nullptr);
    obs_frontend_add_event_callback(frontendEvent, nullptr);
    blog(LOG_INFO, "[ZL Link] " ZL_VERSION " carregado.");
    return true;
}
