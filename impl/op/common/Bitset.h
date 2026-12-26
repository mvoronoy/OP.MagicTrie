#ifndef _OP_TRIE_BITSET__H_
#define _OP_TRIE_BITSET__H_

#include <bit>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <assert.h>

namespace OP::rawbits 
{
    using fast_dim_t = std::uint_fast16_t;

    constexpr inline fast_dim_t nil_c = std::numeric_limits<fast_dim_t>::max();

    /** 
    * @brief Taken multiple arrays `target` each of size N, finds first non-zero bit in any of them.
    * @return index of first bit that is set, or `nil_c` if no bits
    * Examples: 
    *   - find first bit in single array of ints: @code
    *   std::uint64_t ints[4] = {0, 0, 0, 0x10000};
    *   auto index = first_any_set(ints); //returns 0xD0
    *   @endcode
    *
    *   - find first bit in 2 arrays of ints: @code
    *   std::uint64_t ints1[4] = {0, 0, 0, 0x10000}, ints2[4] = {0, 0, 1, 0};
    *   auto index = first_any_set(ints1, ints2); //returns 0x80
    *   @endcode
    */
    template <size_t N, std::unsigned_integral ...Ux>
    constexpr inline fast_dim_t first_any_set(const Ux (& ...target)[N]) noexcept
    {
        using x_t = std::tuple<Ux...>;
        constexpr auto bits_c = std::numeric_limits<std::tuple_element_t<0, x_t> >::digits;

        for (auto i = 0; i < N; ++i)
        {
            const auto x = (target[i] | ...);
            if (x) //test any bit is set
            {
                //count Trailing(!) zeros
                return static_cast<fast_dim_t>(std::countr_zero(x) + i * bits_c);
            }
        }
        return nil_c;
    }


    /** 
    *   @brief same as #first_any_set but scans in reverse order.
    * @return index of last bit that is set, or `nil_c` if no bits. 
    */
    template <size_t N, std::unsigned_integral ...Ux>
    constexpr inline fast_dim_t last_any_set(const Ux (& ...target)[N]) noexcept
    {
        using x_t = std::tuple<Ux...>;
        constexpr auto bits_c = std::numeric_limits<std::tuple_element_t<0, x_t> >::digits;

        for (auto i = N; i > 0; --i)
        {
            const auto j = i - 1u;
            const auto x = (target[j] | ...);
            if (x) //test all bits are set
            {
                return static_cast<fast_dim_t>(std::bit_width(x) + j*bits_c - 1);
            }
        }
        return nil_c;
    }

    /** @brief Return index of bit that is set after 'prev' searching in multiple arrays `target`. 
    * @return index of bit after 'prev' or `nil_c` if no more bits are set.
    */
    template <size_t N, std::unsigned_integral ...Ux>
    constexpr inline fast_dim_t next_any_set(fast_dim_t prev, const Ux (&...target)[N]) noexcept
    {
        using x_t = std::tuple<Ux...>;
        using UInt = std::tuple_element_t<0, x_t>;

        constexpr auto bits_c = std::numeric_limits<UInt>::digits;

        UInt mask = (UInt{1} << (prev % bits_c));
        mask |= mask - 1;
        for (auto i = prev / bits_c; i < N; ++i)
        {
            auto x = (target[i] | ...) & ~mask;
            if (x != 0) //test all bits are set
            {
                return static_cast<fast_dim_t>(std::countr_zero(x) + i*bits_c);
            }
            mask = UInt(0); //reset mask for all other entries
        }
        return nil_c;
    }

    /**Return index of set bit that is equal or follow after 'prev'. May return `nil_c` if no bits are set.*/
    template <std::unsigned_integral UInt, size_t N>
    constexpr inline fast_dim_t next_set_or_this(const UInt (&target)[N], fast_dim_t prev) noexcept
    {
        constexpr auto bits_c = std::numeric_limits<UInt>::digits;
        UInt mask = (UInt{1} << (prev % bits_c)) - 1;
        for (auto i = prev / bits_c; i < N; ++i)
        {
            auto x = target[i] & ~mask;
            if (x != 0) //test all bits are set
            {
                //count Trailing(!) zeros
                return static_cast<fast_dim_t>(std::countr_zero(x) + i*bits_c);
            }
            mask = UInt(0); //reset mask for all other entries
        }
        return nil_c;
    }

    template <std::unsigned_integral UInt, size_t N>
    constexpr inline fast_dim_t prev_set(const UInt (&target)[N], fast_dim_t index) noexcept
    {
        constexpr auto bits_c = std::numeric_limits<UInt>::digits;
        UInt mask = (UInt(1) << (index % bits_c)) - 1;
        for (int i = index / bits_c; i >=0; --i)
        {
            auto x = target[i] & mask;
            if (x != 0) //test all bits are set
            {
                return static_cast<fast_dim_t>(std::bit_width(x) + i*bits_c - 1);
            }
            mask = ~UInt(0); //reset mask for all other entries
        }
        return nil_c;
    }


    /** Set value of bit to 1 at N-size-array of unsigned integral type at position `index` */
    template <std::unsigned_integral UInt, size_t N>
    constexpr void set(UInt (&target)[N], std::uint_fast16_t index) noexcept
    {
        constexpr auto width_c = std::numeric_limits<UInt>::digits;
        const auto entry = index / width_c;
        const auto offset = index % width_c;
        assert(entry < N);
        target[entry] |= 1ull << offset;
    }

    /** Set value of bit to 0 at N-size-array of unsigned integral type at position `index` */
    template <std::unsigned_integral UInt, size_t N>
    constexpr void clear(UInt (&target)[N], fast_dim_t index) noexcept
    {
        constexpr auto width_c = std::numeric_limits<UInt>::digits;
        const auto entry = index / width_c;
        const auto offset = index % width_c;
        assert(entry < N);
        target[entry] &= ~(1ULL << offset);
    }

    /** Set value of all bits to 0 at N-size-array of unsigned integral type */
    template <size_t N, std::unsigned_integral ...Ux>
    constexpr void clear_all(Ux(&...target)[N]) noexcept
    {
        for (size_t i = 0; i < N; ++i)
        {
            ((target[i] = 0), ...);
        }
    }

    /** Invert bit at specified `index`..
    * @return previous state
    */
    template <std::unsigned_integral UInt, size_t N>
    inline bool toggle(UInt (&target)[N], fast_dim_t index) noexcept
    {
        constexpr auto width_c = std::numeric_limits<UInt>::digits;
        const auto entry = index / width_c;
        const auto offset = index % width_c;
        assert(entry < N);
        UInt mask = UInt(1) << (offset);
        return !((target[entry] ^= mask) & mask);
    }

    /** \return value of bit (0 or 1) from N-size-array of unsigned integral type at position `index` */
    template <std::unsigned_integral UInt, size_t N>
    constexpr bool get(const UInt (&target)[N], std::uint_fast16_t index) noexcept
    {
        constexpr auto width_c = std::numeric_limits<UInt>::digits;
        const auto entry = index / width_c;
        const auto offset = index % width_c;
        assert(entry < N);
        return 0 != (target[entry] & ( 1ULL << offset ));
    }

    /** \return number of 1-bits in the array `target` */
    template <std::unsigned_integral UInt, size_t ... Ix>
    constexpr size_t count_bits(const UInt *target, std::index_sequence<Ix...>) noexcept
    {
        return (std::popcount(target[Ix]) + ...);
    }

    /** \return number of 1-bits in the array `target` */
    template <std::unsigned_integral UInt, size_t N>
    constexpr size_t count_bits(UInt (&target)[N]) noexcept
    {
        return count_bits(target, std::make_index_sequence<N>());
    }

    /** \brief compact sequence of char-like to the return type `R` by multiple call `(R << 8 | Cx)...` operation. 
    * Example: \code
    *   std::cout << std::hex << pack_all<std::uint32>('A', 'b', '0') << '\n'; // prints: 416230
    *  \endcode
    */
    template <typename R, typename  ... Cx>
    constexpr R pack_all(Cx ... c) noexcept
    {
        static_assert(
            std::numeric_limits<R>::digits >= (std::numeric_limits<std::make_unsigned_t<Cx> >::digits +...),
            "Sequence of characters overflows result type R"
        );
        R result = 0;
        auto step = [&](auto ch){ 
            result = (result << std::numeric_limits< std::make_unsigned_t<decltype(ch)> >::digits) | ch; 
        };
        ((step(c)),...);
        return result;
    }

}//ns:OP::rawbits

namespace OP::common
{

    namespace details
    {
        constexpr static inline std::uint8_t MultiplyDeBruijnBitPosition[32] =
        {
            0, 9, 1, 10, 13, 21, 2, 29, 11, 14, 16, 18, 22, 25, 3, 30,
            8, 12, 20, 28, 15, 17, 24, 7, 19, 27, 23, 6, 26, 5, 4, 31
        };
    }
    /**
    *   Origin from http://graphics.stanford.edu/~seander/bithacks.html#IntegerLogDeBruijn
    */
    constexpr inline std::uint32_t log2_32(std::uint32_t v) noexcept
    {

        v |= v >> 1; // first round down to one less than a power of 2 
        v |= v >> 2;
        v |= v >> 4;
        v |= v >> 8;
        v |= v >> 16;

        return details::MultiplyDeBruijnBitPosition[static_cast<std::uint32_t>(v * 0x07C4ACDDU) >> 27];
    }

    constexpr inline std::uint32_t log2_64(std::uint64_t v) noexcept
    {
        return v > 0x00000000FFFFFFFFull
            ? log2_32(static_cast<std::uint32_t>(v >> 32)) + 32
            : log2_32(static_cast<std::uint32_t>(v))
            ;
    }

    template <class T>
    constexpr inline std::uint32_t log2(T v) noexcept
    {
        static_assert(std::is_same_v<std::uint64_t, T> 
            || std::is_same_v<std::uint32_t, T>
            || std::is_same_v<std::uint16_t, T>
            || std::is_same_v<std::uint8_t, T>
            , 
            "Only unsigned scalar types are implemented"); 
        if constexpr(std::is_same_v<std::uint64_t, T>)
            return log2_64(v);
        else 
            return log2_32(v);
    }

    /**
    *   Origin from http://graphics.stanford.edu/~seander/bithacks.html#ZerosOnRightMultLookup
    */
    constexpr inline std::uint32_t count_trailing_zero_32(std::uint32_t v) noexcept
    {
        constexpr const std::uint8_t MultiplyDeBruijnBitPosition[32] =
        {
            0, 1, 28, 2, 29, 14, 24, 3, 30, 22, 20, 15, 25, 17, 4, 8,
            31, 27, 13, 23, 21, 19, 16, 7, 26, 12, 18, 6, 11, 5, 10, 9
        };
        return MultiplyDeBruijnBitPosition[static_cast<std::uint32_t>(((v & (~v+1)) * 0x077CB531U)) >> 27];
    }

    constexpr inline std::uint32_t count_trailing_zero_64(std::uint64_t v) noexcept
    {
        return (v & 0x00000000FFFFFFFFul)
            ? count_trailing_zero_32(static_cast<std::uint32_t>(v))
            : count_trailing_zero_32(static_cast<std::uint32_t>(v >> 32)) + 32
            ;
    }
    
    /** Estimate power of 2 that in compare with log2 ceil result up */
    template <class TUInt>
    constexpr inline TUInt ceil_power(TUInt v) noexcept
    {
        --v;
        /* Like :
        v |= v >> 1;
        v |= v >> 2;
        v |= v >> 4;
        v |= v >> 8;
        v |= v >> 16; 
        */
        for (TUInt i = 1; i <= (sizeof(v)<<2); i <<= 1)
        {
            v |= v >> i;
        }
        return ++v;
    }

    /** bit count number for uint32, special thanks to:
    * https://graphics.stanford.edu/%7Eseander/bithacks.html#CountBitsSetParallel
    */
    constexpr inline std::uint32_t popcount_sideways32(std::uint32_t x) noexcept
    {
        x = x - ((x >> 1) & 0x55555555ul);
        x = (x & 0x33333333ul) + ((x >> 2) & 0x33333333ul);
        x = (x + (x >> 4)) & 0x0F0F0F0Ful;
        x = x + (x >> 8) & 0x00FF00FFul;
        x = x + (x >> 16) & 0x0000FFFFul;
        return x & 0x3F;
    }

    /** bit count number for uint64, special thanks to:
    * https://graphics.stanford.edu/%7Eseander/bithacks.html#CountBitsSetParallel
    */
    constexpr inline std::uint64_t popcount_sideways64(std::uint64_t x) noexcept
    {
        x = x - ((x >> 1) & 0x5555555555555555ULL);
        x = (x & 0x3333333333333333ULL) + ((x >> 2) & 0x3333333333333333ULL);
        x = (x + (x >> 4)) & 0x0F0F0F0F0F0F0F0FULL;
        x = x + (x >> 8);
        x = x + (x >> 16);
        x = x + (x >> 32);
        return x & 0x7F;
    }

    template <size_t N, class Int>
    struct BitsetIterator 
    {
        /**bits count in single entry*/
        constexpr static size_t bits_c = std::numeric_limits<Int>::digits;
        
        /**Total bit count managed by this container*/
        constexpr static size_t bit_length_c = bits_c * N;

        using iterator_category = std::random_access_iterator_tag;
        using difference_type = ptrdiff_t;
        using this_t = BitsetIterator<N, Int>;

        BitsetIterator() noexcept 
            : _ptr(nullptr)
            , _offset{} 
        {}

        BitsetIterator(const Int* rhs, size_t offset) noexcept
            : _ptr(rhs)
            , _offset(offset) 
        {}

        inline this_t& operator += (difference_type rhs) noexcept
        {
            _offset += rhs;
            return *this;
        }
        
        inline this_t& operator-=(difference_type rhs) noexcept
        {
            _offset -= rhs;
            return *this;
        }

        inline bool operator*() const
        {
            return operator[](_offset);
        }

        inline bool operator[](size_t index) const noexcept
        {
            assert(index < bit_length_c);
            assert(_ptr);
            return (_ptr[(N - 1) - index / bits_c] & (1ULL << (index % bits_c))) != 0;
        }

        inline this_t& operator++() noexcept
        {
            ++_offset;
            return *this;
        }

        inline this_t& operator--() noexcept
        {
            --_offset;
            return *this;
        }
        
        inline this_t operator++(int) noexcept
        {
            this_t tmp(*this);
            --_offset;
            return tmp;
        }

        inline this_t operator--(int) noexcept
        {
            this_t tmp(*this);
            --_ptr;
            return tmp;
        }
        
        /* inline Iterator operator+(const Iterator& rhs) {return Iterator(_ptr+rhs.ptr);} */
        inline difference_type operator-(const this_t& rhs) const noexcept
        {
            assert(_ptr == rhs._ptr);
            return difference_type(_offset - rhs.offset);
        }
        
        inline this_t operator+(difference_type rhs) const noexcept
        {
            this_t result(*this);
            result._offset += rhs;
            return result;
        }
        
        inline this_t operator-(difference_type rhs) const noexcept
        {
            this_t result(*this);
            result._offset -= rhs;
            return result;
        }
        
        friend inline this_t operator+(difference_type lhs, const this_t& rhs) noexcept
        {
            this_t result(rhs);
            result._offset += lhs;
            return result;
        }
        friend inline this_t operator-(difference_type lhs, const this_t& rhs) noexcept
        {
            this_t result(rhs);
            result._offset = lhs - result._offset;
            return result;
        }

        inline bool operator==(const this_t& rhs) const noexcept
        {
            return  _offset == rhs._offset;
        }
        inline bool operator!=(const this_t& rhs) const noexcept
        {
            return _offset != rhs._offset;
        }
        inline bool operator>(const this_t& rhs) const noexcept
        {
            return _offset > rhs._offset;
        }
        inline bool operator<(const this_t& rhs) const noexcept
        {
            return _offset < rhs._offset;
        }
        inline bool operator>=(const this_t& rhs) const noexcept
        {
            return _offset >= rhs._offset;
        }
        inline bool operator<=(const this_t& rhs) const noexcept
        {
            return _offset <= rhs._offset;
        }
    private:
        const Int* _ptr;
        size_t _offset;
    };
    
    /**Allows iterate over Bitset only for entries that are set*/
    template <class TBitset>
    struct PresenceIterator 
    {
        using iterator_category = std::forward_iterator_tag;
        using difference_type = std::make_signed_t<typename TBitset::fast_dim_t>;
        using fast_dim_t = typename TBitset::fast_dim_t;
        

        typedef PresenceIterator<TBitset> this_t;

        explicit PresenceIterator(const TBitset *owner) noexcept
            : _owner(owner)
            , _pos(owner->first_set())
        {

        }

        PresenceIterator() noexcept
            : _owner(nullptr)
            , _pos(TBitset::nil_c)
        {

        }

        inline fast_dim_t operator*() const noexcept
        {
            return _pos;
        }

        inline this_t& operator ++ () noexcept
        {
            assert(_pos != TBitset::nil_c);
            _pos = _owner->next_set(_pos);
            return *this;
        }

        inline this_t operator ++ (int) noexcept
        {
            auto rv = *this;
            this->operator++();
            return rv;
        }

        inline bool operator==(const this_t& rhs) const noexcept
        {
            return _pos == rhs._pos;
        }

        inline bool operator!=(const this_t& rhs) const noexcept
        {
            return _pos != rhs._pos;
        }

        inline bool operator>(const this_t& rhs) const noexcept
        {
            return _pos > rhs._pos;
        }

        inline bool operator<(const this_t& rhs) const noexcept
        {
            return _pos < rhs._pos;
        }

        inline bool operator>=(const this_t& rhs) const noexcept
        {
            return _pos >= rhs._pos;
        }

        inline bool operator<=(const this_t& rhs) const noexcept
        {
            return _pos <= rhs._pos;
        }

    private:
        fast_dim_t _pos;
        const TBitset *_owner;
    };



    /**Represent bit-set.*/
    template <size_t N = 1, typename Int = std::uint64_t>
    struct Bitset
    {
        static_assert(
            std::is_unsigned_v<Int>,
            "Template parameter Int must be unsigned, like: std::uint8_t, std::uint16_t, std::uint32_t, std::uint64_t");

        friend struct Bitset<N + 1, Int>;
        using this_t = Bitset<N, Int>;

        using const_iterator = BitsetIterator<N, Int>;
        using const_presence_iterator = PresenceIterator<this_t>;

        using fast_dim_t = rawbits::fast_dim_t;
        using atom_t = std::uint8_t;
        
        constexpr static const fast_dim_t nil_c = rawbits::nil_c;
        
        /**bits count in single entry*/
        constexpr static size_t bits_c = const_iterator::bits_c;
        
        /**Total bit count managed by this container*/
        constexpr static size_t bit_length_c = const_iterator::bit_length_c;
        
        constexpr explicit Bitset(Int def = {0}) noexcept
        {
            for(size_t i = 0; i < N; ++i)
                _presence[i] = def;
        }

        /** @return iterator to the first bit of container. Iterator goes over all bits in container. */
        const_iterator begin() const noexcept
        {
            return const_iterator(_presence, 0);
        }

        /** @return iterator to the end of container.  */
        const_iterator end() const noexcept
        {
            return const_iterator(_presence, bit_length_c);
        }

        /** @return first entry of iterator that goes over state 1 (presence) only */
        const_presence_iterator presence_begin() const noexcept
        {
            return const_presence_iterator(this);
        }

        /** @return end of presence iterator */
        const_presence_iterator presence_end() const noexcept
        {
            return const_presence_iterator();
        }

        /** @return index of first bit that is set, or `nil_c` if no bits*/
        constexpr inline fast_dim_t first_set() const noexcept
        {
            return rawbits::first_any_set(_presence);
        }

        constexpr inline fast_dim_t last_set() const noexcept
        {
            return rawbits::last_any_set(_presence);
        }

        /**Return index of bit that is set after 'prev' one. May return `nil_c` if no bits are set.*/
        constexpr inline fast_dim_t next_set(fast_dim_t prev) const noexcept
        {
            return rawbits::next_any_set(prev, _presence);
        }
        
        /**Return index of set bit that is equal or follow after 'prev'. May return `nil_c` if no bits are set.*/
        constexpr inline fast_dim_t next_set_or_this(fast_dim_t prev) const noexcept
        {
            return rawbits::next_set_or_this(_presence, prev);
        }
        
        /**Return index of bit that is set prior 'index' one. May return `nil_c` if no bits are set prior index.*/
        constexpr inline fast_dim_t prev_set(fast_dim_t index) const noexcept
        {
            return rawbits::prev_set(_presence, index);
        }

        /** Count number of bits equal to 1 */
        constexpr inline fast_dim_t count_bits() const noexcept
        {
            return static_cast<fast_dim_t>(_count_bits(std::make_index_sequence<N>()));
        }

        /**Return index of first bit that is not set*/
        constexpr inline fast_dim_t first_clear() const noexcept
        {
            //note 1: to test first clear bit uses inversion (~) so first set bit is detected
            //note 2: that ( x & (~(x) + 1) ) deletes all but the lowest set bit
            for (auto i = 0; i < N; ++i)
            {
                if (_presence[i] != std::numeric_limits<std::uint64_t>::max()) //test all bits are set
                {
                    return static_cast<fast_dim_t>(
                        std::bit_width(~_presence[i] & (_presence[i] + 1)) + i * bits_c - 1);
                }
            }
            return nil_c;
        }
        
        /** Get value 0 or 1 of bit at position `index` */
        constexpr inline bool get(fast_dim_t index) const noexcept
        {
            return rawbits::get(_presence, index);
        }
        
        /** Set value of bit at position `index` */
        inline void set(fast_dim_t index) noexcept
        {
            rawbits::set(_presence, index);
        }
        
        /** Set value of bit at position `index` to 0 */
        inline void clear(fast_dim_t index) noexcept
        {
            rawbits::clear(_presence, index);
        }
        
        /** Set value of bit at position `index` either to 0 or 1 */
        inline void assign(fast_dim_t index, bool val) noexcept
        {
            val ? set(index):clear(index);
        }

        /** Invert bit at specified `index`.. 
        * @return previous state
        */
        inline bool toggle(fast_dim_t index) noexcept
        {
            return rawbits::toggle(_presence, index);
        }

        /** Invert all bits in container */
        constexpr void invert_all() noexcept
        {
            _invert_all(std::make_index_sequence<N>());
        }

        /** Total number of bits in this container. */
        constexpr size_t capacity() const noexcept
        {
            return bit_length_c;
        }

    private:

        template <size_t ... Ix>
        constexpr std::uint64_t _count_bits(std::index_sequence<Ix...>) const noexcept
        {
            if constexpr(sizeof(Int) < 8)
                return (popcount_sideways32(_presence[Ix]) + ...);
            else
                return (popcount_sideways64(_presence[Ix]) + ...);
        }

        template <size_t ... Ix>
        constexpr void _invert_all(std::index_sequence<Ix...>) noexcept
        {
            ((_presence[Ix] = ~_presence[Ix]), ...);
        }


        /**Find position of lowest bit-set*/
        static inline fast_dim_t revert_presence_index(const std::uint64_t presence[N])
        {
            for (auto i = N; i > 0; --i)
            {
                auto j = i - 1u;
                if (presence[j] != 0) //test all bits are set
                {
                    return static_cast<fast_dim_t>(std::bit_width(presence[j]) + j*bits_c - 1);
                }
            }
            return nil_c;
        }
    private:
        Int _presence[N];
    };
        
}//ns:OP::common

#endif //_OP_TRIE_BITSET__H_
