// Copyright (c) The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef OBSCOIN_KERNEL_SIGNET_H
#define OBSCOIN_KERNEL_SIGNET_H

#include <hash.h>
#include <kernel/messagestartchars.h>
#include <uint256.h>
#include <util/strencodings.h>

#include <algorithm>
#include <cstdint>
#include <vector>

namespace kernel {
using namespace util::hex_literals;

// Obsidian Seal Coin default signet challenge: OP_TRUE.
// This is a trivially-satisfiable challenge (explicitly supported by
// CheckSignetBlockSolution), so anyone can mine on the OBS COIN signet.
// Project maintainers may replace this with their own challenge script.
inline const std::vector<uint8_t> SIGNET_DEFAULT_CHALLENGE{
    "51"_hex_v_u8};

/**
 * Return the message start bytes for a signet: the first four bytes of the
 * double-SHA256 hash of the serialized signet challenge script (BIP325)
 */
inline MessageStartChars GetSignetMessageStart(const std::vector<uint8_t>& signet_challenge)
{
    HashWriter h{};
    h << signet_challenge;
    const uint256 hash = h.GetHash();
    MessageStartChars msg_start;
    std::copy_n(hash.begin(), 4, msg_start.begin());
    return msg_start;
}
} // namespace kernel

#endif // OBSCOIN_KERNEL_SIGNET_H
