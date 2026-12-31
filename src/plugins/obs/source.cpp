// SPDX-License-Identifier: GPL-2.0-or-later
// ZL Link para OBS: fonte que recebe, filtro que envia uma fonte e envio da saída principal.
#include "i18n.h"
#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/platform.h>
#include <media-io/video-io.h>
#include "ndi_audio.h"
#include "window.h"
#include <QDialog>
#include <QMainWindow>
#include <QPointer>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <memory>
#include <thread>
#include <vector>

OBS_DECLARE_MODULE()
MODULE_EXPORT const char* obs_module_name(void) { return "ZL Link"; }
MODULE_EXPORT const char* obs_module_description(void) { return zosma::tr("Imagem e áudio entre computadores pela rede local.", "Video and audio between computers over your local network.", "Imagen y audio entre equipos por la red local."); }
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
    obs_properties_add_text(props, "about", zosma::tr("ZL Link " ZL_VERSION " · um produto 1Byte Labs", "ZL Link " ZL_VERSION " · a 1Byte Labs product", "ZL Link " ZL_VERSION " · un producto de 1Byte Labs"), OBS_TEXT_INFO);
    auto* site = obs_properties_add_button(props, "website", "1bytelabs.com.br", nullptr);
    obs_property_button_set_type(site, OBS_BUTTON_URL);
    static char url[] = "https://1bytelabs.com.br";
    obs_property_button_set_url(site, url);
}
void addChannel(obs_properties_t* props) {
    auto* list = obs_properties_add_list(props, "channel", zosma::tr("Enviar como", "Send as", "Enviar como"), OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    for (int i = 1; i <= 16; ++i) {
        char name[16];
        std::snprintf(name, sizeof(name), "ZL Link %02d", i);
        obs_property_list_add_int(list, name, i);
    }
    obs_properties_add_float_slider(props, "gain_db", zosma::tr("Volume enviado (dB)", "Send volume (dB)", "Volumen enviado (dB)"), -60.0, 6.0, 0.1);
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

// ---- Imagem da saída principal ----
// O OBS entrega o áudio mixado depois da imagem do mesmo instante. Cada quadro espera aqui até o áudio
// da mesma hora passar, e a compressão fica fora do thread de vídeo do OBS.
struct VideoSender {
    static constexpr std::size_t maxFrames = 64; // cobre a maior espera do OBS (cerca de 1 s a 60 fps)
    struct Frame { uint64_t time; std::vector<uint8_t> pixels; };
    Sender& sender;
    int width, height, fpsNum, fpsDen;
    std::mutex mutex;
    std::condition_variable ready;
    std::deque<Frame> waiting;
    std::vector<std::vector<uint8_t>> spare;
    uint64_t audioUntil = 0;
    bool stopping = false;
    std::thread worker;

    VideoSender(Sender& owner, const obs_video_info& info)
        : sender(owner), width(static_cast<int>(info.output_width)), height(static_cast<int>(info.output_height)),
          fpsNum(static_cast<int>(info.fps_num)), fpsDen(static_cast<int>(info.fps_den)) {
        worker = std::thread([this] {
            Frame frame {};
            for (;;) {
                {
                    std::unique_lock lock(mutex);
                    if (!frame.pixels.empty()) spare.push_back(std::move(frame.pixels));
                    ready.wait(lock, [this] {
                        return stopping || (!waiting.empty() && (waiting.front().time <= audioUntil || waiting.size() >= maxFrames));
                    });
                    if (stopping) return;
                    frame = std::move(waiting.front());
                    waiting.pop_front();
                }
                sender.audio.sendVideo({ frame.pixels.data(), width, height, width * 2, false, false }, fpsNum, fpsDen);
            }
        });
        video_scale_info scale {};
        scale.format = VIDEO_FORMAT_UYVY;
        scale.width = info.output_width;
        scale.height = info.output_height;
        scale.range = VIDEO_RANGE_PARTIAL;
        scale.colorspace = VIDEO_CS_709;
        obs_add_raw_video_callback(&scale, receive, this);
    }
    ~VideoSender() {
        obs_remove_raw_video_callback(receive, this);
        { std::lock_guard lock(mutex); stopping = true; }
        ready.notify_one();
        worker.join();
    }
    void audioReached(uint64_t time) {
        { std::lock_guard lock(mutex); audioUntil = time; }
        ready.notify_one();
    }
    static void receive(void* data, video_data* frame) {
        auto* self = static_cast<VideoSender*>(data);
        if (self->sender.audio.status.load() != 2) return; // ninguém recebendo
        const std::size_t row = static_cast<std::size_t>(self->width) * 2;
        std::vector<uint8_t> pixels;
        {
            std::lock_guard lock(self->mutex);
            if (!self->spare.empty()) { pixels = std::move(self->spare.back()); self->spare.pop_back(); }
        }
        pixels.resize(row * static_cast<std::size_t>(self->height));
        for (int y = 0; y < self->height; ++y)
            std::memcpy(pixels.data() + row * y, frame->data[0] + static_cast<std::size_t>(frame->linesize[0]) * y, row);
        {
            std::lock_guard lock(self->mutex);
            if (self->waiting.size() >= maxFrames) self->waiting.pop_front();
            self->waiting.push_back({ frame->timestamp, std::move(pixels) });
        }
        self->ready.notify_one();
    }
};

// ---- Saída principal: imagem e áudio mixado (faixa 1), ligada no menu Ferramentas ----
std::unique_ptr<Sender> mainSender;
std::unique_ptr<VideoSender> mainVideo;
std::mutex videoMutex; // o thread de áudio usa mainVideo enquanto o menu pode recriá-lo
obs_source_t* mainSettingsSource = nullptr;

void mainAudio(void*, size_t, audio_data* frame) {
    if (!mainSender) return;
    mainSender->push(frame->data, frame->frames);
    std::lock_guard lock(videoMutex);
    if (mainVideo) mainVideo->audioReached(frame->timestamp + frame->frames * 1000000000ULL / obsRate());
}
void stopMainOutput() {
    if (!mainSender) return;
    obs_remove_raw_audio_callback(0, mainAudio, nullptr);
    mainVideo.reset();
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
    obs_video_info info {};
    std::unique_ptr<VideoSender> retired;
    if (!obs_data_get_bool(settings, "video")) {
        std::lock_guard lock(videoMutex);
        retired = std::move(mainVideo);
    } else if (!mainVideo && obs_get_video_info(&info)) {
        auto created = std::make_unique<VideoSender>(*mainSender, info);
        std::lock_guard lock(videoMutex);
        mainVideo = std::move(created);
    }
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
// Fonte oculta que guarda e aplica a configuração da janela do menu Ferramentas.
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
    obs_data_set_default_bool(settings, "video", true);
}
obs_properties_t* mainProperties(void*) {
    auto* props = obs_properties_create();
    obs_properties_add_bool(props, "enabled", zosma::tr("Enviar a saída principal (áudio mixado)", "Send the program output (mixed audio)", "Enviar la salida principal (audio mezclado)"));
    obs_properties_add_bool(props, "video", zosma::tr("Enviar também a imagem", "Send video too", "Enviar también la imagen"));
    addChannel(props);
    addAbout(props);
    return props;
}
void createMainSettings() {
    if (mainSettingsSource) return;
    char* file = obs_module_config_path("output.json");
    obs_data_t* settings = file && os_file_exists(file) ? obs_data_create_from_json_file(file) : nullptr;
    bfree(file);
    mainSettingsSource = obs_source_create_private("zl_link_output", zosma::tr("ZL Link - envio", "ZL Link - sending", "ZL Link - envío"), settings);
    obs_data_release(settings);
}
QPointer<QDialog> mainWindow;
void releaseMainSettings() {
    delete mainWindow.data();
    stopMainOutput();
    obs_source_release(mainSettingsSource);
    mainSettingsSource = nullptr;
}
void frontendEvent(obs_frontend_event event, void*) {
    if (event == OBS_FRONTEND_EVENT_FINISHED_LOADING) createMainSettings();
    else if (event == OBS_FRONTEND_EVENT_EXIT) releaseMainSettings();
}
SendState readMain() {
    obs_data_t* data = obs_source_get_settings(mainSettingsSource);
    SendState state { obs_data_get_bool(data, "enabled"), obs_data_get_bool(data, "video"),
                      static_cast<int>(obs_data_get_int(data, "channel")), gainFrom(data) };
    obs_data_release(data);
    return state;
}
void writeMain(const SendState& state) {
    obs_data_t* data = obs_data_create();
    obs_data_set_bool(data, "enabled", state.enabled);
    obs_data_set_bool(data, "video", state.video);
    obs_data_set_int(data, "channel", state.channel);
    obs_data_set_double(data, "gain_db", state.gainDb);
    obs_source_update(mainSettingsSource, data); // chama mainUpdate, que aplica e salva
    obs_data_release(data);
}
void openMainSettings(void*) {
    createMainSettings();
    if (!mainWindow) {
        auto* parent = static_cast<QMainWindow*>(obs_frontend_get_main_window());
        mainWindow = createZlWindow(parent, { readMain, writeMain, [](float& left, float& right) {
            if (!mainSender) return 0;
            left = mainSender->audio.peaks[0].exchange(0.f);
            right = mainSender->audio.peaks[1].exchange(0.f);
            return static_cast<int>(mainSender->audio.status.load());
        } });
    }
    mainWindow->show();
    mainWindow->raise();
    mainWindow->activateWindow();
}

// ---- Fonte: recebe ----
struct Source {
    obs_source_t* source;
    zosma::NdiAudio audio;
    std::atomic_bool stopping { false };
    std::thread output;
    int rate;
    // A imagem espera o mesmo tempo que o áudio fica na fila, para os dois saírem juntos.
    struct Picture { uint64_t due; int width, height, stride; bool bgra, alpha; std::vector<uint8_t> pixels; };
    std::mutex pictureMutex;
    std::condition_variable pictureReady;
    std::deque<Picture> pictures;
    std::thread screen;
    explicit Source(obs_source_t* value) : source(value), rate(obsRate()) {
        audio.prepare(rate);
        audio.receiveMode = true;
        audio.receiveBlock = rate / 100;
        audio.enabled = true;
        audio.onVideo = [this](const zosma::VideoFrame& frame) { keep(frame); };
    }
    void keep(const zosma::VideoFrame& frame) {
        const auto row = static_cast<std::size_t>(frame.width) * (frame.bgra ? 4 : 2);
        if (static_cast<std::size_t>(frame.stride) < row) return;
        const auto delay = zosma::receiveTarget(rate / 100, rate) * 1000000000ULL / rate;
        Picture picture { os_gettime_ns() + delay, frame.width, frame.height, static_cast<int>(row), frame.bgra, frame.alpha, {} };
        picture.pixels.resize(row * frame.height);
        for (int y = 0; y < frame.height; ++y)
            std::memcpy(picture.pixels.data() + row * y, frame.data + static_cast<std::size_t>(frame.stride) * y, row);
        std::lock_guard lock(pictureMutex);
        if (pictures.size() >= 30) pictures.pop_front();
        pictures.push_back(std::move(picture));
        pictureReady.notify_one();
    }
    void show(const Picture& picture) {
        obs_source_frame frame {};
        frame.data[0] = const_cast<uint8_t*>(picture.pixels.data());
        frame.linesize[0] = static_cast<uint32_t>(picture.stride);
        frame.width = static_cast<uint32_t>(picture.width);
        frame.height = static_cast<uint32_t>(picture.height);
        frame.timestamp = picture.due;
        if (picture.bgra) {
            frame.format = picture.alpha ? VIDEO_FORMAT_BGRA : VIDEO_FORMAT_BGRX;
            frame.full_range = true;
        } else {
            frame.format = VIDEO_FORMAT_UYVY;
            video_format_get_parameters(VIDEO_CS_709, VIDEO_RANGE_PARTIAL, frame.color_matrix,
                                        frame.color_range_min, frame.color_range_max);
        }
        obs_source_output_video(source, &frame);
    }
    void playVideo() {
        bool visible = false;
        while (!stopping.load()) {
            Picture picture {};
            {
                std::unique_lock lock(pictureMutex);
                pictureReady.wait_for(lock, std::chrono::milliseconds(200), [this] { return !pictures.empty() || stopping.load(); });
                if (!pictures.empty()) { picture = std::move(pictures.front()); pictures.pop_front(); }
            }
            if (!picture.pixels.empty()) {
                os_sleepto_ns(picture.due);
                show(picture);
                visible = true;
            } else if (visible && audio.status.load() != 2) { // emissor saiu: limpa a tela
                obs_source_output_video(source, nullptr);
                visible = false;
            }
        }
    }
    ~Source() {
        stopping = true;
        pictureReady.notify_one();
        if (output.joinable()) output.join();
        audio.processing = false;
        audio.stop(); // encerra quem chama keep() antes de soltar a fila de imagem
        if (screen.joinable()) screen.join();
    }
    void update(obs_data_t* settings) {
        audio.selectSource(obs_data_get_string(settings, "ndi_source"));
        audio.sendDb = 0.0f; // o volume é o do mixer do OBS
    }
    void start() {
        obs_source_set_async_unbuffered(source, true);
        audio.start();
        screen = std::thread([this] { playVideo(); });
        output = std::thread([this] {
            const int count = rate / 100;
            std::vector<float> left(count), right(count);
            bool primed = false;
            uint64_t deadline = os_gettime_ns();
            while (!stopping.load()) {
                const bool active = obs_source_active(source);
                audio.processing = active || obs_source_showing(source); // prévia do modo estúdio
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
    obs_property_list_add_string(list, zosma::tr("Escolha a fonte", "Choose a source", "Elija la fuente"), "");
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
    auto* list = obs_properties_add_list(props, "ndi_source", zosma::tr("Receber de", "Receive from", "Recibir de"), OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
    fillSources(list, state);
    if (state) obs_properties_add_button2(props, "refresh", zosma::tr("Atualizar lista", "Refresh list", "Actualizar lista"), refreshList, state);
    addAbout(props);
    return props;
}
}

bool obs_module_load(void) {
    obs_source_info source {};
    source.id = "zl_link_source";
    source.type = OBS_SOURCE_TYPE_INPUT;
    source.output_flags = OBS_SOURCE_ASYNC_VIDEO | OBS_SOURCE_AUDIO | OBS_SOURCE_DO_NOT_DUPLICATE;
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
