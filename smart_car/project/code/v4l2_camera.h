#ifndef _V4L2_CAMERA_H_
#define _V4L2_CAMERA_H_

#include <stddef.h>
#include <stdint.h>

class V4L2Camera {
public:
    V4L2Camera();
    ~V4L2Camera();

    /**
     * 采集格式优先级：GREY → YUYV（真灰度/抽 Y，无 JPEG 解码）→ MJPEG（压缩 JPEG，VOFA 用 format 27）
     */
    int init(const char *dev_name, int width, int height);
    int get_frame(uint8_t **buf, uint32_t *len);
    void release_frame();
    void close_camera();

    int width() const { return img_width; }
    int height() const { return img_height; }
    /** VOFA ImgFormat：Grayscale8=24，JPG=27 */
    int vofa_img_format() const { return cap_fmt == CAP_MJPEG ? 27 : 24; }
    bool is_mjpeg() const { return cap_fmt == CAP_MJPEG; }

private:
    enum CapFmt { CAP_NONE, CAP_GREY, CAP_YUYV, CAP_MJPEG };

    int fd;
    struct buffer {
        void *start;
        size_t length;
    };
    struct buffer *buffers;
    unsigned int n_buffers;
    int cur_buf_index;

    int img_width;
    int img_height;
    unsigned int bytesperline;
    CapFmt cap_fmt;
    uint8_t *gray_work;
    size_t gray_work_bytes;

    static void teardown_mmap_buffers(int fd, buffer *bufs, unsigned int n_bufs);
    static int peek_first_frame_is_jpeg(int fd, buffer *bufs);
};

#endif
