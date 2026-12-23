/* xr_sync.h — transport-agnostic multiplayer pose synchronisation.
 * Packets are fixed-size binary records (little-endian) with a CRC-16.
 * The host / POORIA layer moves bytes over any transport (WebSocket, TCP);
 * this module only encodes, validates, orders, and interpolates.
 * Server-authoritative: higher sequence numbers win; stale packets are
 * dropped. No hidden state, no allocation in the hot path.
 */
#ifndef XR_SYNC_H
#define XR_SYNC_H

#include "xr_math.h"
#include <stdint.h>

#define XR_SYNC_PACKET_SIZE 64
#define XR_SYNC_MAGIC 0x50525831u /* "XR1P" */

typedef struct {
    uint32_t sequence;
    uint32_t session_id;
    int32_t entity_id;
    XrVec3 position;
    XrQuat rotation;
    float scale;
    uint32_t timestamp_ms;
} XrSyncPose;

int  xr_sync_encode(const XrSyncPose *pose, unsigned char out[XR_SYNC_PACKET_SIZE]);
int  xr_sync_decode(const unsigned char in[XR_SYNC_PACKET_SIZE], XrSyncPose *out);
int  xr_sync_is_newer(uint32_t incoming_seq, uint32_t current_seq);
XrPose xr_sync_interpolate(XrPose from, XrPose to, float t);
uint16_t xr_sync_crc16(const unsigned char *data, int length);

#endif
