// SPDX-License-Identifier: GPL-2.0-or-later
// Carrega o módulo no libobs e confere os três caminhos com o NDI real.
#include <obs.h>
#include <util/platform.h>
#include "ndi_audio.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
namespace {
void require(bool okay, const char* text) {
    std::fprintf(stderr, "%s: %s\n", okay ? "ok" : "FALHOU", text);
    if (!okay) std::exit(1);
}
std::atomic<float> heard { 0.f };
void capture(void*, obs_source_t*, const audio_data* frame, bool) {
    if (!frame->data[0]) return;
    const auto* left = reinterpret_cast<const float*>(frame->data[0]);
    for (uint32_t i = 0; i < frame->frames; ++i) if (std::abs(left[i]) > heard.load()) heard = std::abs(left[i]);
}
std::string find(zosma::NdiAudio& audio, const char* wanted) {
    for (const auto& name : audio.sources()) if (name.find(wanted) != std::string::npos) return name;
    return {};
}
// Alimenta um receptor ZL Link até chegar som, enquanto `feed` produz o áudio.
template<class Feed> bool receives(const char* wanted, Feed feed) {
    zosma::NdiAudio receive;
    receive.prepare(48000);
    receive.receiveMode = true; receive.enabled = true; receive.processing = true;
    receive.start();
    std::array<float, 480> left {}, right {};
    bool selected = false, sound = false;
    for (int i = 0; i < 1500 && !sound; ++i) {
        feed();
        if (!selected) {
            const auto name = find(receive, wanted);
            if (!name.empty()) { receive.selectSource(name); selected = true; }
        }
        if (receive.receiveQueue.pop(left.data(), right.data(), left.size(), receive.receiveEpoch.load()))
            for (float v : left) sound = sound || std::abs(v) > 0.1f;
        os_sleep_ms(10);
    }
    receive.stop();
    return sound;
}
}
int main(int argc, char** argv) {
    require(argc == 3, "caminho do modulo e pasta data/libobs");
    require(obs_startup("en-US", nullptr, nullptr), "iniciar libobs");
    obs_audio_info audio {}; audio.samples_per_sec = 48000; audio.speakers = SPEAKERS_STEREO;
    require(obs_reset_audio(&audio), "iniciar audio");
    // Sem vídeo o libobs não monta a mixagem principal.
    obs_add_data_path(argv[2]);
    obs_video_info video {};
    video.graphics_module = "libobs-d3d11"; video.fps_num = 30; video.fps_den = 1;
    video.base_width = video.output_width = 64; video.base_height = video.output_height = 64;
    video.output_format = VIDEO_FORMAT_NV12; video.colorspace = VIDEO_CS_709; video.range = VIDEO_RANGE_PARTIAL;
    video.gpu_conversion = true; video.scale_type = OBS_SCALE_BILINEAR;
    require(obs_reset_video(&video) == OBS_VIDEO_SUCCESS, "iniciar video");
    obs_module_t* module {};
    require(obs_open_module(&module, argv[1], nullptr) == MODULE_SUCCESS, "carregar modulo");
    require(obs_init_module(module), "iniciar modulo");

    std::array<float, 480> tone {}; tone.fill(0.3f);

    // 1. Fonte recebe.
    auto* settings = obs_data_create();
    auto* source = obs_source_create("zl_link_source", "teste", settings, nullptr);
    require(source != nullptr, "criar fonte");
    obs_source_add_audio_capture_callback(source, capture, nullptr);
    obs_source_inc_active(source);
    {
        zosma::NdiAudio send;
        send.prepare(48000); send.slot = 15; send.enabled = true; send.processing = true; send.start();
        bool selected = false;
        for (int i = 0; i < 1500 && heard.load() < 0.25f; ++i) {
            send.queue.push(tone.data(), tone.data(), tone.size());
            if (!selected && i % 20 == 0) {
                auto* props = obs_source_properties(source);
                // Clica em "Atualizar lista" como a janela de propriedades faz.
                require(obs_property_button_clicked(obs_properties_get(props, "refresh"), source), "atualizar lista");
                auto* list = obs_properties_get(props, "ndi_source");
                for (size_t j = 0; j < obs_property_list_item_count(list); ++j) {
                    const std::string value = obs_property_list_item_string(list, j);
                    if (value.find("ZL Link 15") != std::string::npos) {
                        obs_data_set_string(settings, "ndi_source", value.c_str()); selected = true;
                    }
                }
                obs_properties_destroy(props);
                if (selected) obs_source_update(source, settings);
            }
            os_sleep_ms(10);
        }
        require(heard.load() >= 0.25f, "fonte entrega o audio recebido");
    }
    obs_source_dec_active(source);
    obs_source_remove_audio_capture_callback(source, capture, nullptr);
    obs_source_release(source);

    // Uma fonte de audio comum, alimentada pelo teste.
    obs_source_info feeder {};
    feeder.id = "zl_test_feeder"; feeder.type = OBS_SOURCE_TYPE_INPUT; feeder.output_flags = OBS_SOURCE_AUDIO;
    feeder.get_name = [](void*) { return "feeder"; };
    feeder.create = [](obs_data_t*, obs_source_t* s) { return static_cast<void*>(s); };
    feeder.destroy = [](void*) {};
    obs_register_source(&feeder);
    auto* input = obs_source_create("zl_test_feeder", "entrada", nullptr, nullptr);
    obs_set_output_source(0, input);
    // Alimenta em tempo real, num thread próprio, com relógio contínuo como um microfone.
    std::atomic_bool stop { false };
    std::thread feeding([&] {
        uint64_t next = os_gettime_ns();
        while (!stop.load()) {
            obs_source_audio frame {};
            frame.data[0] = frame.data[1] = reinterpret_cast<const uint8_t*>(tone.data());
            frame.frames = static_cast<uint32_t>(tone.size()); frame.speakers = SPEAKERS_STEREO;
            frame.format = AUDIO_FORMAT_FLOAT_PLANAR; frame.samples_per_sec = 48000; frame.timestamp = next;
            obs_source_output_audio(input, &frame);
            next += 10000000ULL;
            os_sleepto_ns(next);
        }
    });
    auto feed = [] {};

    // 2. Filtro envia.
    auto* filterSettings = obs_data_create();
    obs_data_set_int(filterSettings, "channel", 14);
    auto* filter = obs_source_create_private("zl_link_filter", "filtro", filterSettings);
    obs_source_filter_add(input, filter);
    require(receives("ZL Link 14", feed), "filtro envia o audio da fonte");
    obs_source_filter_remove(input, filter);
    obs_source_release(filter);

    // 3. Saida principal (menu Ferramentas).
    auto* outputSettings = obs_data_create();
    obs_data_set_bool(outputSettings, "enabled", true);
    obs_data_set_int(outputSettings, "channel", 13);
    auto* output = obs_source_create_private("zl_link_output", "saida", outputSettings);
    require(receives("ZL Link 13", feed), "saida principal envia o audio mixado");

    // 4. Imagem: a fonte recebe o quadro da saida principal.
    auto* videoSettings = obs_data_create();
    auto* viewer = obs_source_create("zl_link_source", "imagem", videoSettings, nullptr);
    obs_source_inc_active(viewer);
    obs_source_inc_showing(viewer);
    bool picture = false, chosen = false;
    for (int i = 0; i < 1500 && !picture; ++i) {
        if (!chosen && i % 20 == 0) {
            auto* props = obs_source_properties(viewer);
            obs_property_button_clicked(obs_properties_get(props, "refresh"), viewer);
            auto* list = obs_properties_get(props, "ndi_source");
            for (size_t j = 0; j < obs_property_list_item_count(list); ++j) {
                const std::string value = obs_property_list_item_string(list, j);
                if (value.find("ZL Link 13") != std::string::npos) {
                    obs_data_set_string(videoSettings, "ndi_source", value.c_str()); chosen = true;
                }
            }
            obs_properties_destroy(props);
            if (chosen) obs_source_update(viewer, videoSettings);
        }
        if (auto* frame = obs_source_get_frame(viewer)) {
            picture = frame->width == 64 && frame->height == 64;
            obs_source_release_frame(viewer, frame);
        }
        os_sleep_ms(10);
    }
    require(picture, "fonte recebe a imagem da saida principal");
    obs_source_dec_showing(viewer);
    obs_source_dec_active(viewer);
    obs_source_release(viewer);
    obs_data_release(videoSettings);
    obs_source_release(output);

    stop = true;
    feeding.join();
    obs_set_output_source(0, nullptr);
    obs_source_release(input);
    obs_data_release(settings); obs_data_release(filterSettings); obs_data_release(outputSettings);
    obs_wait_for_destroy_queue();
    obs_shutdown();
    std::puts("Plugin OBS: os quatro caminhos passaram");
    return 0;
}
