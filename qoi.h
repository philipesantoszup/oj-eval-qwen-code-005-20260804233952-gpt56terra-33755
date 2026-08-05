#ifndef QOI_FORMAT_CODEC_QOI_H_
#define QOI_FORMAT_CODEC_QOI_H_

#include "utils.h"

constexpr uint8_t QOI_OP_INDEX_TAG = 0x00;
constexpr uint8_t QOI_OP_DIFF_TAG  = 0x40;
constexpr uint8_t QOI_OP_LUMA_TAG  = 0x80;
constexpr uint8_t QOI_OP_RUN_TAG   = 0xc0;
constexpr uint8_t QOI_OP_RGB_TAG   = 0xfe;
constexpr uint8_t QOI_OP_RGBA_TAG  = 0xff;
constexpr uint8_t QOI_PADDING[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u};
constexpr uint8_t QOI_MASK_2 = 0xc0;

/**
 * @brief encode the raw pixel data of an image to qoi format.
 *
 * @param[in] width image width in pixels
 * @param[in] height image height in pixels
 * @param[in] channels number of color channels, 3 = RGB, 4 = RGBA
 * @param[in] colorspace image color space, 0 = sRGB with linear alpha, 1 = all channels linear
 *
 * @return bool true if it is a valid qoi format image, false otherwise
 */
bool QoiEncode(uint32_t width, uint32_t height, uint8_t channels, uint8_t colorspace = 0);

/**
 * @brief decode the qoi format of an image to raw pixel data
 *
 * @param[out] width image width in pixels
 * @param[out] height image height in pixels
 * @param[out] channels number of color channels, 3 = RGB, 4 = RGBA
 * @param[out] colorspace image color space, 0 = sRGB with linear alpha, 1 = all channels linear
 *
 * @return bool true if it is a valid qoi format image, false otherwise
 */
bool QoiDecode(uint32_t &width, uint32_t &height, uint8_t &channels, uint8_t &colorspace);


bool QoiEncode(uint32_t width, uint32_t height, uint8_t channels, uint8_t colorspace) {
    const uint64_t pixel_count = static_cast<uint64_t>(width) * height;
    if (width == 0 || height == 0 || (channels != 3 && channels != 4) || colorspace > 1) {
        return false;
    }

    auto read_u8 = [](uint8_t &value) {
        value = QoiReadU8();
        return static_cast<bool>(std::cin);
    };

    QoiWriteChar('q');
    QoiWriteChar('o');
    QoiWriteChar('i');
    QoiWriteChar('f');
    QoiWriteU32(width);
    QoiWriteU32(height);
    QoiWriteU8(channels);
    QoiWriteU8(colorspace);

    uint8_t history[64][4];
    memset(history, 0, sizeof(history));

    uint8_t previous[4] = {0u, 0u, 0u, 255u};
    uint8_t run = 0;

    for (uint64_t position = 0; position < pixel_count; ++position) {
        uint8_t pixel[4] = {0u, 0u, 0u, 255u};
        if (!read_u8(pixel[0]) || !read_u8(pixel[1]) || !read_u8(pixel[2]) ||
            (channels == 4 && !read_u8(pixel[3]))) {
            return false;
        }

        if (pixel[0] == previous[0] && pixel[1] == previous[1] &&
            pixel[2] == previous[2] && pixel[3] == previous[3]) {
            ++run;
            if (run == 62 || position + 1 == pixel_count) {
                QoiWriteU8(static_cast<uint8_t>(QOI_OP_RUN_TAG | (run - 1)));
                run = 0;
            }
        } else {
            if (run != 0) {
                QoiWriteU8(static_cast<uint8_t>(QOI_OP_RUN_TAG | (run - 1)));
                run = 0;
            }

            const int index = QoiColorHash(pixel[0], pixel[1], pixel[2], pixel[3]);
            if (history[index][0] == pixel[0] && history[index][1] == pixel[1] &&
                history[index][2] == pixel[2] && history[index][3] == pixel[3]) {
                QoiWriteU8(static_cast<uint8_t>(QOI_OP_INDEX_TAG | index));
            } else {
                memcpy(history[index], pixel, sizeof(pixel));

                if (pixel[3] == previous[3]) {
                    const int red_diff = static_cast<int>(pixel[0]) - previous[0];
                    const int green_diff = static_cast<int>(pixel[1]) - previous[1];
                    const int blue_diff = static_cast<int>(pixel[2]) - previous[2];
                    const int red_green_diff = red_diff - green_diff;
                    const int blue_green_diff = blue_diff - green_diff;

                    if (red_diff >= -2 && red_diff <= 1 && green_diff >= -2 &&
                        green_diff <= 1 && blue_diff >= -2 && blue_diff <= 1) {
                        QoiWriteU8(static_cast<uint8_t>(
                            QOI_OP_DIFF_TAG | ((red_diff + 2) << 4) |
                            ((green_diff + 2) << 2) | (blue_diff + 2)));
                    } else if (green_diff >= -32 && green_diff <= 31 &&
                               red_green_diff >= -8 && red_green_diff <= 7 &&
                               blue_green_diff >= -8 && blue_green_diff <= 7) {
                        QoiWriteU8(static_cast<uint8_t>(QOI_OP_LUMA_TAG | (green_diff + 32)));
                        QoiWriteU8(static_cast<uint8_t>(
                            ((red_green_diff + 8) << 4) | (blue_green_diff + 8)));
                    } else {
                        QoiWriteU8(QOI_OP_RGB_TAG);
                        QoiWriteU8(pixel[0]);
                        QoiWriteU8(pixel[1]);
                        QoiWriteU8(pixel[2]);
                    }
                } else {
                    QoiWriteU8(QOI_OP_RGBA_TAG);
                    QoiWriteU8(pixel[0]);
                    QoiWriteU8(pixel[1]);
                    QoiWriteU8(pixel[2]);
                    QoiWriteU8(pixel[3]);
                }
            }
        }

        memcpy(previous, pixel, sizeof(pixel));
    }

    for (uint8_t value : QOI_PADDING) QoiWriteU8(value);
    return static_cast<bool>(std::cout);
}

bool QoiDecode(uint32_t &width, uint32_t &height, uint8_t &channels, uint8_t &colorspace) {
    auto read_u8 = [](uint8_t &value) {
        if (std::cin.rdbuf()->sgetc() == std::char_traits<char>::eof()) return false;
        value = QoiReadU8();
        return static_cast<bool>(std::cin);
    };

    uint8_t header[14];
    for (uint8_t &value : header) {
        if (!read_u8(value)) return false;
    }

    if (header[0] != 'q' || header[1] != 'o' || header[2] != 'i' || header[3] != 'f') {
        return false;
    }

    width = static_cast<uint32_t>(header[4]) << 24 |
            static_cast<uint32_t>(header[5]) << 16 |
            static_cast<uint32_t>(header[6]) << 8 |
            static_cast<uint32_t>(header[7]);
    height = static_cast<uint32_t>(header[8]) << 24 |
             static_cast<uint32_t>(header[9]) << 16 |
             static_cast<uint32_t>(header[10]) << 8 |
             static_cast<uint32_t>(header[11]);
    channels = header[12];
    colorspace = header[13];

    const uint64_t pixel_count = static_cast<uint64_t>(width) * height;
    if (width == 0 || height == 0 || (channels != 3 && channels != 4) || colorspace > 1) {
        return false;
    }

    uint8_t history[64][4];
    memset(history, 0, sizeof(history));

    uint8_t pixel[4] = {0u, 0u, 0u, 255u};
    uint8_t run = 0;

    for (uint64_t position = 0; position < pixel_count; ++position) {
        if (run != 0) {
            --run;
        } else {
            uint8_t operation;
            if (!read_u8(operation)) return false;

            if (operation == QOI_OP_RGB_TAG) {
                if (!read_u8(pixel[0]) || !read_u8(pixel[1]) || !read_u8(pixel[2])) {
                    return false;
                }
            } else if (operation == QOI_OP_RGBA_TAG) {
                if (!read_u8(pixel[0]) || !read_u8(pixel[1]) || !read_u8(pixel[2]) ||
                    !read_u8(pixel[3])) {
                    return false;
                }
            } else if ((operation & QOI_MASK_2) == QOI_OP_INDEX_TAG) {
                memcpy(pixel, history[operation & 0x3f], sizeof(pixel));
            } else if ((operation & QOI_MASK_2) == QOI_OP_DIFF_TAG) {
                pixel[0] = static_cast<uint8_t>(pixel[0] + ((operation >> 4 & 0x03) - 2));
                pixel[1] = static_cast<uint8_t>(pixel[1] + ((operation >> 2 & 0x03) - 2));
                pixel[2] = static_cast<uint8_t>(pixel[2] + ((operation & 0x03) - 2));
            } else if ((operation & QOI_MASK_2) == QOI_OP_LUMA_TAG) {
                uint8_t second_byte;
                if (!read_u8(second_byte)) return false;

                const int green_diff = (operation & 0x3f) - 32;
                pixel[0] = static_cast<uint8_t>(
                    pixel[0] + green_diff + ((second_byte >> 4) - 8));
                pixel[1] = static_cast<uint8_t>(pixel[1] + green_diff);
                pixel[2] = static_cast<uint8_t>(
                    pixel[2] + green_diff + ((second_byte & 0x0f) - 8));
            } else {
                run = operation & 0x3f;
                if (run > pixel_count - position - 1) return false;
            }
        }

        memcpy(history[QoiColorHash(pixel[0], pixel[1], pixel[2], pixel[3])], pixel, sizeof(pixel));
        QoiWriteU8(pixel[0]);
        QoiWriteU8(pixel[1]);
        QoiWriteU8(pixel[2]);
        if (channels == 4) QoiWriteU8(pixel[3]);
    }

    for (uint8_t expected : QOI_PADDING) {
        uint8_t actual;
        if (!read_u8(actual) || actual != expected) return false;
    }

    return static_cast<bool>(std::cout);
}

#endif // QOI_FORMAT_CODEC_QOI_H_
