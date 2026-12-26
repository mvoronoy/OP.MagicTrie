#ifndef _OP_TRIE_TRIERESIDENCE__H_
#define _OP_TRIE_TRIERESIDENCE__H_

#include <op/vtm/SegmentManager.h>
#include <op/common/Bitset.h>
#include <op/common/Unsigned.h>
#include <op/trie/TriePosition.h>

namespace OP::trie
{
    /** Plain data structure to store metainformation of trie */
    struct TrieHeader
    {
        using FarAddress = vtm::FarAddress;

        constexpr static inline std::uint64_t signature_c = 
            OP::rawbits::pack_all<std::uint64_t>('O', 'P', 'M', 't', 'r', 'i', 'e');

        TrieHeader()
            : _count(0)
            , _nodes_allocated(0)
            , _version(0)
        {
        }

        constexpr bool is_valid() const noexcept
        {
            return _signature == signature_c;
        }

        const std::uint64_t _signature = signature_c;

        /**Where root resides*/
        FarAddress _root;
        /**Total count of terminal entries*/
        std::uint64_t _count;
        /**Number of nodes (pages) allocated*/
        std::uint64_t _nodes_allocated;
        /** Total version of trie */
        trie_version_t _version;
    };

}//ns:OP::trie

#endif //_OP_TRIE_TRIERESIDENCE__H_
