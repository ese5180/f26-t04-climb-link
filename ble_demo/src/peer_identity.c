/* SPDX-License-Identifier: Apache-2.0 */
#include <errno.h>
#include <string.h>
#include "peer_identity.h"
int peer_identity_encode(uint8_t *payload, const char *self, const char *partner)
{
    if (!payload || !self || !partner || !*self || !*partner ||
        strlen(self) >= PEER_ID_SIZE || strlen(partner) >= PEER_ID_SIZE) { return -EINVAL; }
    memset(payload, 0, PEER_ID_PAYLOAD_SIZE);
    memcpy(payload, self, strlen(self));
    memcpy(payload + PEER_ID_SIZE, partner, strlen(partner));
    return 0;
}
bool peer_identity_matches(const uint8_t *payload, size_t len, const char *self, const char *partner)
{
    uint8_t expected[PEER_ID_PAYLOAD_SIZE];
    return payload && len == sizeof(expected) &&
        !peer_identity_encode(expected, partner, self) &&
        !memcmp(payload, expected, sizeof(expected));
}
