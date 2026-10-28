/* SPDX-License-Identifier: Apache-2.0 */
#ifndef PEER_IDENTITY_H
#define PEER_IDENTITY_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define PEER_ID_SIZE 8
#define PEER_ID_PAYLOAD_SIZE (2 * PEER_ID_SIZE)
int peer_identity_encode(uint8_t *payload, const char *self, const char *partner);
bool peer_identity_matches(const uint8_t *payload, size_t len, const char *self, const char *partner);
#endif
