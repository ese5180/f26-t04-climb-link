/* SPDX-License-Identifier: Apache-2.0 */
#include <assert.h>
#include <string.h>
#include "peer_identity.h"
int main(void)
{
    uint8_t payload[PEER_ID_PAYLOAD_SIZE];
    assert(peer_identity_encode(payload, "BELAYER", "CLIMBER") == 0);
    assert(peer_identity_matches(payload, sizeof(payload), "CLIMBER", "BELAYER"));
    assert(!peer_identity_matches(payload, sizeof(payload), "BELAYER", "CLIMBER"));
    assert(!peer_identity_matches(payload, sizeof(payload)-1, "CLIMBER", "BELAYER"));
    assert(peer_identity_encode(payload, "BELAYER", "OTHER") == 0);
    assert(!peer_identity_matches(payload, sizeof(payload), "CLIMBER", "BELAYER"));
    assert(peer_identity_encode(payload, "OTHER", "CLIMBER") == 0);
    assert(!peer_identity_matches(payload, sizeof(payload), "CLIMBER", "BELAYER"));
    assert(peer_identity_encode(payload, "BELAYER", "CLIMBER") == 0);
    payload[7] = '!'; /* Missing canonical terminator must not pass prefix comparison. */
    assert(!peer_identity_matches(payload, sizeof(payload), "CLIMBER", "BELAYER"));
    assert(!peer_identity_matches(NULL, sizeof(payload), "CLIMBER", "BELAYER"));
    assert(peer_identity_encode(payload, "TOO-LONG", "CLIMBER") != 0);
    assert(peer_identity_encode(payload, "", "CLIMBER") != 0);
    return 0;
}
