#include "vofa_camera_stream.hpp"
#include <stdio.h>
#include <time.h>

VofaCameraStream::VofaCameraStream() : inited_(false) {}

int VofaCameraStream::init(const Config &cfg) {
    cfg_ = cfg;
    return init();
}

int VofaCameraStream::init() {
    if (tcp_.init(cfg_.tcp_host, cfg_.tcp_port) == 0)
        printf("TCP connected to %s:%u\n", cfg_.tcp_host, (unsigned)cfg_.tcp_port);
    else
        printf("TCP connection failed\n");

    if (cam_.init(cfg_.video_dev, cfg_.width, cfg_.height) < 0) {
        printf("Camera init failed.\n");
        inited_ = false;
        return -1;
    }
    inited_ = true;
    return 0;
}

void VofaCameraStream::on_frame_sent() {}

void VofaCameraStream::run_forever() {
    if (!inited_) {
        if (init() < 0)
            return;
    }

    const uint32_t gray_bytes = (uint32_t)cam_.width() * (uint32_t)cam_.height();
    const bool mjpeg_mode = cam_.is_mjpeg();
    const int vofa_fmt = cam_.vofa_img_format();
    const int ich = cfg_.image_ch;

    char vofa_header[96];
    uint8_t *frame_data = NULL;
    uint32_t frame_len = 0;

    struct timespec t_window0;
    clock_gettime(CLOCK_MONOTONIC, &t_window0);
    uint32_t frames_ok = 0;
    uint32_t gray_jpeg_warn = 0;

    while (1) {
        if (cam_.get_frame(&frame_data, &frame_len) != 0)
            continue;

        int header_len;
        if (mjpeg_mode) {
            if (frame_len < 4 || frame_data[0] != 0xFF || frame_data[1] != 0xD8) {
                printf("MJPEG frame missing SOI, len=%u\n", frame_len);
                cam_.release_frame();
                continue;
            }
            header_len = snprintf(vofa_header, sizeof(vofa_header),
                "image:%d,%u,-1,-1,%d\n", ich, frame_len, vofa_fmt);
        } else {
            if (frame_len >= 2 && frame_data[0] == 0xFF && frame_data[1] == 0xD8) {
                if ((gray_jpeg_warn++ % 60u) == 0u)
                    printf("WARN: gray mode but payload is JPEG (ff d8). "
                           "Driver may be MJPEG-only; rebuild will use format 27 path.\n");
                cam_.release_frame();
                continue;
            }
            if (frame_len != gray_bytes) {
                printf("unexpected gray len %u (expect %u)\n", frame_len, gray_bytes);
                cam_.release_frame();
                continue;
            }
            header_len = snprintf(vofa_header, sizeof(vofa_header),
                "image:%d,%u,%d,%d,%d\n", ich, frame_len,
                cam_.width(), cam_.height(), vofa_fmt);
        }

        if (header_len <= 0 || (uint32_t)header_len >= sizeof(vofa_header)) {
            cam_.release_frame();
            continue;
        }
        uint32_t hlen = (uint32_t)header_len;
        if (tcp_.send_data((uint8_t *)vofa_header, hlen) != hlen) {
            printf("TCP send header failed\n");
        } else if (tcp_.send_data(frame_data, frame_len) != frame_len) {
            printf("TCP send payload incomplete\n");
        } else {
            frames_ok++;
            on_frame_sent();
            if (cfg_.print_fps) {
                struct timespec now;
                clock_gettime(CLOCK_MONOTONIC, &now);
                double dt = (now.tv_sec - t_window0.tv_sec)
                    + (now.tv_nsec - t_window0.tv_nsec) * 1e-9;
                if (dt >= 1.0) {
                    printf("[fps] %.1f (%s %dx%d, fmt=%d, ok/s)\n",
                        (double)frames_ok / dt,
                        mjpeg_mode ? "MJPEG" : "gray8",
                        cam_.width(), cam_.height(), vofa_fmt);
                    frames_ok = 0;
                    t_window0 = now;
                }
            }
        }
        cam_.release_frame();
    }
}
