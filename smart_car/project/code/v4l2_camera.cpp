#include "v4l2_camera.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <linux/videodev2.h>

V4L2Camera::V4L2Camera()
    : fd(-1), buffers(NULL), n_buffers(0), cur_buf_index(-1),
      img_width(0), img_height(0), bytesperline(0), cap_fmt(CAP_NONE),
      gray_work(NULL), gray_work_bytes(0) {}

V4L2Camera::~V4L2Camera() {
    close_camera();
}

static int try_s_fmt(int fd, int width, int height, uint32_t pixfmt, struct v4l2_format *out) {
    struct v4l2_format fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.width = width;
    fmt.fmt.pix.height = height;
    fmt.fmt.pix.pixelformat = pixfmt;
    fmt.fmt.pix.field = V4L2_FIELD_NONE;
    if (ioctl(fd, VIDIOC_S_FMT, &fmt) < 0)
        return -1;
    *out = fmt;
    return 0;
}

static void pack_grey_tight(const uint8_t *src, unsigned int bpl, int w, int h, uint8_t *dst) {
    for (int y = 0; y < h; y++)
        memcpy(dst + (size_t)y * (size_t)w, src + (size_t)y * bpl, (size_t)w);
}

static void yuyv_to_y(const uint8_t *src, unsigned int bpl, int w, int h, uint8_t *dst) {
    for (int y = 0; y < h; y++) {
        const uint8_t *row = src + (size_t)y * bpl;
        uint8_t *drow = dst + (size_t)y * (size_t)w;
        for (int x = 0; x < w; x++)
            drow[x] = row[(size_t)x * 2];
    }
}

void V4L2Camera::teardown_mmap_buffers(int fd, buffer *bufs, unsigned int n_bufs) {
    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ioctl(fd, VIDIOC_STREAMOFF, &type);
    if (bufs) {
        for (unsigned int i = 0; i < n_bufs; ++i)
            munmap(bufs[i].start, bufs[i].length);
    }
    struct v4l2_requestbuffers req;
    memset(&req, 0, sizeof(req));
    req.count = 0;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;
    ioctl(fd, VIDIOC_REQBUFS, &req);
}

/** 已 STREAMON、已 QBUF：取一帧判断是否为 JPEG（部分驱动 S_FMT=GREY 仍输出 MJPEG） */
int V4L2Camera::peek_first_frame_is_jpeg(int fd, buffer *bufs) {
    struct v4l2_buffer buf;
    memset(&buf, 0, sizeof(buf));
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;

    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd, &fds);
    struct timeval tv;
    tv.tv_sec = 2;
    tv.tv_usec = 0;
    if (select(fd + 1, &fds, NULL, NULL, &tv) <= 0)
        return -1;
    if (ioctl(fd, VIDIOC_DQBUF, &buf) < 0)
        return -1;

    uint8_t *p = (uint8_t *)bufs[buf.index].start;
    int is_jpeg = (buf.bytesused >= 2 && p[0] == 0xFF && p[1] == 0xD8);

    ioctl(fd, VIDIOC_QBUF, &buf);
    return is_jpeg;
}

int V4L2Camera::init(const char *dev_name, int width, int height) {
    fd = open(dev_name, O_RDWR | O_NONBLOCK, 0);
    if (fd == -1) {
        perror("Opening video device");
        return -1;
    }

    struct v4l2_format fmt;
    memset(&fmt, 0, sizeof(fmt));
    cap_fmt = CAP_NONE;

    int grey_set = try_s_fmt(fd, width, height, V4L2_PIX_FMT_GREY, &fmt);
    if (grey_set == 0 && fmt.fmt.pix.bytesperline > 0
        && fmt.fmt.pix.bytesperline >= fmt.fmt.pix.width) {
        cap_fmt = CAP_GREY;
        printf("V4L2: GREY %ux%u bytesperline=%u\n",
               fmt.fmt.pix.width, fmt.fmt.pix.height, fmt.fmt.pix.bytesperline);
    } else {
        if (grey_set == 0)
            printf("V4L2: GREY 不可用 bytesperline=%u，尝试 YUYV/MJPEG\n",
                   fmt.fmt.pix.bytesperline);
        int yuyv_set = try_s_fmt(fd, width, height, V4L2_PIX_FMT_YUYV, &fmt);
        if (yuyv_set == 0 && fmt.fmt.pix.bytesperline >= fmt.fmt.pix.width * 2u) {
            cap_fmt = CAP_YUYV;
            printf("V4L2: YUYV %ux%u bytesperline=%u (output GREY8, Y-only)\n",
                   fmt.fmt.pix.width, fmt.fmt.pix.height, fmt.fmt.pix.bytesperline);
        } else if (yuyv_set == 0) {
            printf("V4L2: YUYV 不可用 bytesperline=%u（需>=2*宽），尝试 MJPEG\n",
                   fmt.fmt.pix.bytesperline);
        }
    }

    if (cap_fmt == CAP_NONE && try_s_fmt(fd, width, height, V4L2_PIX_FMT_MJPEG, &fmt) == 0) {
        cap_fmt = CAP_MJPEG;
        printf("V4L2: MJPEG %ux%u (VOFA format 27)\n",
               fmt.fmt.pix.width, fmt.fmt.pix.height);
    }

    if (cap_fmt == CAP_NONE) {
        fprintf(stderr, "V4L2: no usable GREY/YUYV/MJPEG at %dx%d. v4l2-ctl --list-formats-ext\n",
                width, height);
        close(fd);
        fd = -1;
        return -1;
    }

    img_width = (int)fmt.fmt.pix.width;
    img_height = (int)fmt.fmt.pix.height;
    bytesperline = fmt.fmt.pix.bytesperline;
    gray_work_bytes = (size_t)img_width * (size_t)img_height;

    if (cap_fmt == CAP_YUYV || (cap_fmt == CAP_GREY && bytesperline > (unsigned)img_width)) {
        gray_work = (uint8_t *)malloc(gray_work_bytes);
        if (!gray_work) {
            perror("malloc gray_work");
            close(fd);
            fd = -1;
            return -1;
        }
    }

    struct v4l2_requestbuffers req;
    memset(&req, 0, sizeof(req));
    req.count = 4;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;

    if (-1 == ioctl(fd, VIDIOC_REQBUFS, &req)) {
        perror("Requesting Buffer");
        close_camera();
        return -1;
    }

    buffers = (struct buffer *)calloc(req.count, sizeof(*buffers));
    for (n_buffers = 0; n_buffers < req.count; ++n_buffers) {
        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = n_buffers;

        if (-1 == ioctl(fd, VIDIOC_QUERYBUF, &buf)) {
            perror("Querying Buffer");
            close_camera();
            return -1;
        }

        buffers[n_buffers].length = buf.length;
        buffers[n_buffers].start = mmap(NULL, buf.length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, buf.m.offset);
        if (MAP_FAILED == buffers[n_buffers].start) {
            perror("mmap");
            close_camera();
            return -1;
        }
    }

    for (unsigned int i = 0; i < n_buffers; ++i) {
        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;
        if (-1 == ioctl(fd, VIDIOC_QBUF, &buf)) {
            perror("Queue Buffer");
            close_camera();
            return -1;
        }
    }

    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (-1 == ioctl(fd, VIDIOC_STREAMON, &type)) {
        perror("Start Capture");
        close_camera();
        return -1;
    }

    if (cap_fmt == CAP_GREY || cap_fmt == CAP_YUYV) {
        int pj = V4L2Camera::peek_first_frame_is_jpeg(fd, buffers);
        if (pj == 1) {
            printf("V4L2: 首帧为 JPEG，驱动未真输出灰度/YUYV，切换 MJPEG\n");
            V4L2Camera::teardown_mmap_buffers(fd, buffers, n_buffers);
            free(buffers);
            buffers = NULL;
            n_buffers = 0;
            if (gray_work) {
                free(gray_work);
                gray_work = NULL;
            }

            if (try_s_fmt(fd, width, height, V4L2_PIX_FMT_MJPEG, &fmt) < 0) {
                perror("MJPEG after JPEG probe");
                close(fd);
                fd = -1;
                return -1;
            }
            cap_fmt = CAP_MJPEG;
            img_width = (int)fmt.fmt.pix.width;
            img_height = (int)fmt.fmt.pix.height;
            bytesperline = fmt.fmt.pix.bytesperline;
            gray_work_bytes = (size_t)img_width * (size_t)img_height;

            memset(&req, 0, sizeof(req));
            req.count = 4;
            req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
            req.memory = V4L2_MEMORY_MMAP;
            if (-1 == ioctl(fd, VIDIOC_REQBUFS, &req)) {
                perror("Requesting Buffer (MJPEG)");
                close(fd);
                fd = -1;
                return -1;
            }
            buffers = (struct buffer *)calloc(req.count, sizeof(*buffers));
            for (n_buffers = 0; n_buffers < req.count; ++n_buffers) {
                struct v4l2_buffer buf;
                memset(&buf, 0, sizeof(buf));
                buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
                buf.memory = V4L2_MEMORY_MMAP;
                buf.index = n_buffers;
                if (-1 == ioctl(fd, VIDIOC_QUERYBUF, &buf)) {
                    perror("Querying Buffer (MJPEG)");
                    close_camera();
                    return -1;
                }
                buffers[n_buffers].length = buf.length;
                buffers[n_buffers].start = mmap(NULL, buf.length, PROT_READ | PROT_WRITE,
                    MAP_SHARED, fd, buf.m.offset);
                if (MAP_FAILED == buffers[n_buffers].start) {
                    perror("mmap (MJPEG)");
                    close_camera();
                    return -1;
                }
            }
            for (unsigned int i = 0; i < n_buffers; ++i) {
                struct v4l2_buffer buf;
                memset(&buf, 0, sizeof(buf));
                buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
                buf.memory = V4L2_MEMORY_MMAP;
                buf.index = i;
                if (-1 == ioctl(fd, VIDIOC_QBUF, &buf)) {
                    perror("Queue Buffer (MJPEG)");
                    close_camera();
                    return -1;
                }
            }
            if (-1 == ioctl(fd, VIDIOC_STREAMON, &type)) {
                perror("Start Capture (MJPEG)");
                close_camera();
                return -1;
            }
        } else if (pj < 0) {
            fprintf(stderr, "V4L2: 灰度/YUYV 首帧探测失败（超时或 DQBUF 错误）\n");
        }
    }

    return 0;
}

int V4L2Camera::get_frame(uint8_t **buf, uint32_t *len) {
    struct v4l2_buffer v4l2_buf;
    memset(&v4l2_buf, 0, sizeof(v4l2_buf));
    v4l2_buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    v4l2_buf.memory = V4L2_MEMORY_MMAP;

    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd, &fds);
    struct timeval tv;
    tv.tv_sec = 2;
    tv.tv_usec = 0;
    int r = select(fd + 1, &fds, NULL, NULL, &tv);

    if (r == -1) {
        if (errno == EINTR) return -1;
        perror("select");
        return -1;
    }
    if (r == 0) {
        fprintf(stderr, "select timeout\n");
        return -1;
    }

    if (-1 == ioctl(fd, VIDIOC_DQBUF, &v4l2_buf)) {
        if (errno == EAGAIN) return -1;
        perror("Dequeue Buffer");
        return -1;
    }

    cur_buf_index = v4l2_buf.index;
    uint8_t *src = (uint8_t *)buffers[v4l2_buf.index].start;

    if (cap_fmt == CAP_MJPEG) {
        *buf = src;
        *len = v4l2_buf.bytesused;
        return 0;
    }

    if (cap_fmt == CAP_YUYV) {
        yuyv_to_y(src, bytesperline, img_width, img_height, gray_work);
        *buf = gray_work;
        *len = (uint32_t)gray_work_bytes;
    } else if (gray_work) {
        pack_grey_tight(src, bytesperline, img_width, img_height, gray_work);
        *buf = gray_work;
        *len = (uint32_t)gray_work_bytes;
    } else {
        *buf = src;
        *len = (uint32_t)gray_work_bytes;
    }

    return 0;
}

void V4L2Camera::release_frame() {
    if (cur_buf_index != -1) {
        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = cur_buf_index;
        ioctl(fd, VIDIOC_QBUF, &buf);
        cur_buf_index = -1;
    }
}

void V4L2Camera::close_camera() {
    if (gray_work) {
        free(gray_work);
        gray_work = NULL;
        gray_work_bytes = 0;
    }
    cap_fmt = CAP_NONE;
    img_width = img_height = 0;
    bytesperline = 0;

    if (fd != -1) {
        enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        ioctl(fd, VIDIOC_STREAMOFF, &type);
        if (buffers) {
            for (unsigned int i = 0; i < n_buffers; ++i) {
                munmap(buffers[i].start, buffers[i].length);
            }
            free(buffers);
            buffers = NULL;
            n_buffers = 0;
        }
        close(fd);
        fd = -1;
    }
    cur_buf_index = -1;
}
