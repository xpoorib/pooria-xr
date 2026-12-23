#include "xr_sync.h"
#include <string.h>

uint16_t xr_sync_crc16(const unsigned char *data, int length) {
    uint16_t crc = 0xFFFFu;
    for (int i = 0; i < length; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (int bit = 0; bit < 8; bit++)
            crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u) : (uint16_t)(crc << 1);
    }
    return crc;
}

static void put_u32(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)(v & 0xFFu); p[1] = (unsigned char)((v >> 8) & 0xFFu);
    p[2] = (unsigned char)((v >> 16) & 0xFFu); p[3] = (unsigned char)((v >> 24) & 0xFFu);
}
static void put_f32(unsigned char *p, float v) { uint32_t u; memcpy(&u, &v, 4); put_u32(p, u); }
static uint32_t get_u32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static float get_f32(const unsigned char *p) { uint32_t u = get_u32(p); float v; memcpy(&v, &u, 4); return v; }

int xr_sync_encode(const XrSyncPose *pose, unsigned char out[XR_SYNC_PACKET_SIZE]) {
    if (!pose || !out) return 0;
    memset(out, 0, XR_SYNC_PACKET_SIZE);
    put_u32(out + 0, XR_SYNC_MAGIC);
    put_u32(out + 4, pose->sequence);
    put_u32(out + 8, pose->session_id);
    put_u32(out + 12, (uint32_t)pose->entity_id);
    put_f32(out + 16, pose->position.x); put_f32(out + 20, pose->position.y); put_f32(out + 24, pose->position.z);
    put_f32(out + 28, pose->rotation.x); put_f32(out + 32, pose->rotation.y);
    put_f32(out + 36, pose->rotation.z); put_f32(out + 40, pose->rotation.w);
    put_f32(out + 44, pose->scale);
    put_u32(out + 48, pose->timestamp_ms);
    put_u32(out + 60, xr_sync_crc16(out, 60));
    return 1;
}

int xr_sync_decode(const unsigned char in[XR_SYNC_PACKET_SIZE], XrSyncPose *out) {
    if (!in || !out) return 0;
    if (get_u32(in + 0) != XR_SYNC_MAGIC) return 0;
    if (get_u32(in + 60) != xr_sync_crc16(in, 60)) return 0;
    out->sequence = get_u32(in + 4);
    out->session_id = get_u32(in + 8);
    out->entity_id = (int32_t)get_u32(in + 12);
    out->position = xr_vec3(get_f32(in + 16), get_f32(in + 20), get_f32(in + 24));
    out->rotation = xr_quat_normalize((XrQuat){ get_f32(in + 28), get_f32(in + 32), get_f32(in + 36), get_f32(in + 40) });
    out->scale = get_f32(in + 44);
    out->timestamp_ms = get_u32(in + 48);
    return 1;
}

int xr_sync_is_newer(uint32_t incoming_seq, uint32_t current_seq) {
    /* Serial-number comparison (RFC 1982): handles wrap-around. */
    return (int32_t)(incoming_seq - current_seq) > 0;
}

XrPose xr_sync_interpolate(XrPose from, XrPose to, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return xr_pose_lerp(from, to, t);
}
