// The weather scene the API draws for the top of the weather screen
// (GET /weather/scene): a picture in the panel's three inks.
//
// The bytes are a 12-byte header and two planes. The header is "LDSC", a
// version byte, a flags byte, width and height as big-endian 16-bit numbers,
// and two unused bytes. The black plane follows, then the red one, each one
// bit per pixel with the leftmost pixel in the highest bit; 1 means ink.
#ifndef SCENE_PICTURE_H
#define SCENE_PICTURE_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace ScenePicture {

const int16_t WIDTH = 800;
const int16_t HEIGHT = 150;
const size_t HEADER_BYTES = 12;
const size_t PLANE_BYTES = (size_t)(WIDTH / 8) * HEIGHT;
const size_t TOTAL_BYTES = HEADER_BYTES + 2 * PLANE_BYTES;

const uint8_t VERSION = 1;
const uint8_t FLAG_WHITE_TEXT = 0x01;

// Whether these bytes are a complete scene this firmware can draw.
inline bool isValid(const uint8_t* data, size_t length) {
    return data != nullptr && length == TOTAL_BYTES && memcmp(data, "LDSC", 4) == 0 && data[4] == VERSION &&
           ((data[6] << 8) | data[7]) == WIDTH && ((data[8] << 8) | data[9]) == HEIGHT;
}

// Whether text over the scene is printed in white; otherwise in black.
inline bool whiteText(const uint8_t* data) {
    return (data[5] & FLAG_WHITE_TEXT) != 0;
}

inline const uint8_t* blackPlane(const uint8_t* data) {
    return data + HEADER_BYTES;
}

inline const uint8_t* redPlane(const uint8_t* data) {
    return data + HEADER_BYTES + PLANE_BYTES;
}

} // namespace ScenePicture

#endif
