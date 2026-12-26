#pragma once
#ifndef _OP_LEXICO_LEXCODEC__H_
#define _OP_LEXICO_LEXCODEC__H_

#include <cassert>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <bit>
#include <variant>

#include <op/common/BitBuilder.h>

/**
 * \file
 * \brief Golomb-like lexicographical encoding and decoding routines for integral,
 *        floating-point, and variant numeric values.
 *
 * Routines in this header serialize numbers into a bit stream (`TBitBuilder`, e.g.
 * `OP::common::BitBuilder`) such that raw bitwise / lexicographical comparison of
 * encoded bit sequences preserves the natural numerical ordering (`a < b` implies
 * `encoded(a) < encoded(b)`), including negative numbers, signed/unsigned integers,
 * floating-point values, `+-0.0`, `+-inf`, and `+-NaN`.
 */
namespace OP::lexico
{

    /**
     * \brief Compile-time algorithm modifier tags for Golomb-like codecs.
     */
    namespace codevars
    {
        /**
         * \brief Tag type controlling bitwise inversion of Golomb-encoded output/input.
         *
         * When enabled (e.g. via `invert_code_c`), prefix run bits, stop bits, sign bits,
         * and payload bits are inverted so that larger magnitudes produce lexicographically
         * smaller bit sequences (used for negative numbers).
         */
        struct invert_code
        {
            bool _value = false;
            /** \brief Default constructor (inversion disabled). */
            constexpr invert_code() noexcept = default;
            /** \brief Construct with explicit inversion flag. */
            constexpr invert_code(bool value) noexcept :_value(value) {}
        };

        /** \brief Predefined compile-time tag instance enabling bitwise inversion. */
        constexpr inline invert_code invert_code_c{ true };

        /**
         * \brief Tag type indicating section padding behavior in algorithm packs.
         */
        struct section_pad
        {
            bool _value = false;
            /** \brief Default constructor (padding disabled). */
            constexpr section_pad() noexcept = default;
            /** \brief Construct with explicit padding flag. */
            constexpr section_pad(bool value) noexcept :_value(value) {}
        };

        /**
         * \brief Check at compile time whether any tag in `tx...` matches type `T` with `_value == true`.
         *
         * \tparam T Tag struct type to search for (e.g., `invert_code`, `section_pad`).
         * \tparam Tx Parameter pack of tag instance types.
         * \param tx Tag instances passed as non-type template parameters.
         * \return `true` if at least one `tx` has type `T` and `_value == true`; `false` otherwise.
         */
        template <class T, class ...Tx>
        constexpr inline bool check(const Tx&...tx) noexcept
        {
            return ((std::is_same_v<T, Tx> && tx._value) || ...);
        }


    }//ns:codevars

    /**
     * \brief Encode zero as a 3-bit lexicographical classifier prefix.
     *
     * Appends `0b100` (positive zero, matching `RealNumberPresentation::positive_zero_c`)
     * by default, or `0b011` (negative zero, matching `RealNumberPresentation::negative_zero_c`)
     * when `codevars::invert_code_c` is specified in `algorithms...`.
     *
     * \tparam algorithms Optional compile-time algorithm tags (`codevars::invert_code`).
     * \tparam TBitBuilder Bit-stream builder type providing `append_uint(uint, bits)`.
     * \param builder Target bit builder receiving the encoded bits.
     * \return Reference to `builder`.
     */
    template <auto ...algorithms, class TBitBuilder>
    inline TBitBuilder& encode_zero(TBitBuilder& builder)
    {
        using namespace codevars;

        if constexpr (check<invert_code>(algorithms...))
        {
            builder.append_uint(0b011u, 3); //matches to RealNumberPresentation's (nz)
        }
        else
        {
            builder.append_uint(0b100u, 3); //matches to RealNumberPresentation's (pz)
        }
        return builder;
    }

    /**
     * \brief Encode the 3-bit sign/category prefix of an integer value.
     *
     * Writes a 3-bit prefix matching `RealNumberPresentation` classifiers so integers
     * share ordering boundaries with floating-point representations:
     * - `v < 0`: `0b001` (negative number, positive exponent `nnpe`)
     * - `v == 0`: `0b100` (positive zero `pz`)
     * - `v > 0`: `0b110` (positive number, positive exponent `pnpe`)
     *
     * If `codevars::invert_code_c` is specified in `algorithms...`, the 3-bit code
     * is bitwise inverted prior to appending.
     *
     * \tparam algorithms Optional compile-time algorithm tags (`codevars::invert_code`).
     * \tparam TBitBuilder Bit-stream builder type providing `append_uint(uint, bits)`.
     * \tparam Int Integer type of `v`.
     * \param builder Target bit builder receiving the 3-bit prefix.
     * \param v Integer value whose sign category is encoded.
     * \return Reference to `builder`.
     */
    template <auto ...algorithms, class TBitBuilder, class Int>
    inline TBitBuilder& encode_sign(TBitBuilder& builder, Int v)
    {
        using namespace codevars;

        constexpr unsigned bit_len_c = 3;
        unsigned code = (v < 0)
            ? 0b001u /*(nnpe)*/
            : (v == 0 ? 0b100u : 0b110u/*(pnpe)*/);

        if constexpr (check<invert_code>(algorithms...))
            code = ~code;

        builder.append_uint(code, bit_len_c);
        return builder;
    }


    /**
     * \brief Encode an unsigned integer using Golomb-like variable-length lexicographical coding.
     *
     * For `v == 0`, delegates to \ref encode_zero(builder), producing `100` (3 bits).
     * For `v > 0` with `k = std::bit_width(v)`:
     * - Normal mode: appends `k` unary `1` bits, a `0` stop bit, and the `k`-bit value `v`.
     * - Inverted mode (`codevars::invert_code_c` in `algorithms...`): appends `k` unary `0` bits,
     *   a `1` stop bit, and the `k`-bit bitwise complement `~v`.
     *
     * Example encodings (normal mode):
     * - `0u` -> `"100"`
     * - `1u` -> `"101"`
     * - `std::numeric_limits<uint64_t>::max()` -> `"ffffffffffffffff7fffffffffffffff8"` (hex)
     *
     * \tparam algorithms Optional compile-time algorithm tags (`codevars::invert_code`).
     * \tparam TBitBuilder Bit-stream builder type providing `append_uint`, `append_0`, `append_1`.
     * \tparam UInt Unsigned integral type (`std::unsigned_integral<UInt>`).
     * \param builder Target bit builder receiving the encoded bits.
     * \param v Unsigned integer value to encode.
     * \return Reference to `builder`.
     */
    template <auto ...algorithms, class TBitBuilder, class UInt>
        requires std::unsigned_integral<UInt>
    inline TBitBuilder& golomb_code(TBitBuilder& builder, UInt v)
    {
        using namespace codevars;

        if (v == 0)
        {
            return encode_zero(builder);
        }

        const uint_fast8_t ln2 = std::bit_width(v);
        //create 1...1 mask
        const UInt mask = ln2 == std::numeric_limits<UInt>::digits
            ? (std::numeric_limits<UInt>::max()) //avoid UB on overflow
            : (UInt(1) << ln2) - 1;
        if constexpr (check<invert_code>(algorithms...))
        {
            builder
                .append_uint(static_cast<UInt>(~mask), ln2)
                .append_1() //stop bit    
                .append_uint(static_cast<UInt>(~v), ln2);
        }
        else
        {
            builder
                .append_uint(mask, ln2)
                .append_0() //stop bit    
                .append_uint(v, ln2);
        }
        return builder;
    }

    /**
     * \brief Encode a signed integer using Golomb-like lexicographical coding.
     *
     * Non-negative values (`v >= 0`) are cast to the corresponding unsigned type and encoded
     * with \ref golomb_code(TBitBuilder&, UInt). Negative values (`v < 0`) take the unsigned
     * magnitude `static_cast<std::make_unsigned_t<Int>>(-v)` and encode it with
     * `golomb_code<codevars::invert_code_c>`, ensuring negative values sort lexicographically
     * before zero and positive values, and larger negative numbers (`-1`) sort after smaller
     * ones (`-2`).
     *
     * Example encodings:
     * - `0` -> `"100"`
     * - `2` -> `"11010"`
     * - `-2` -> `"00101"`
     *
     * \note When comparing mixed signed values alongside an explicit sign prefix, prepend
     *       \ref encode_sign before \ref golomb_code, or use \ref encode.
     *
     * \tparam TBitBuilder Bit-stream builder type.
     * \tparam Int Signed integral type (`std::signed_integral<Int>`).
     * \param builder Target bit builder receiving the encoded bits.
     * \param v Signed integer value to encode.
     * \return Reference to `builder`.
     */
    template <class TBitBuilder, class Int>
        requires std::signed_integral<Int>
    inline TBitBuilder& golomb_code(TBitBuilder& builder, Int v)
    {
        using namespace codevars;

        using local_uint_t = std::make_unsigned_t<Int>;
        //for positive numbers use UInt version
        if (v >= 0)
        {
            return golomb_code(
                builder, static_cast<local_uint_t>(v));
        }

        local_uint_t mantis = static_cast<local_uint_t>(-v);//make abs
        return golomb_code<invert_code_c>(builder, mantis);
    }

    /**
     * \brief Decode the 3-bit sign/category prefix previously written by \ref encode_sign
     *        or \ref RealNumberPresentation::decompose.
     *
     * Reads 3 bits starting at bit offset `from` (applying bitwise inversion if
     * `codevars::invert_code_c` is specified in `algorithms...`) and splits them into
     * individual classifier flags:
     * - Bit 2 (`0b100`): `sign` (`true` for non-negative, `false` for negative)
     * - Bit 1 (`0b010`): `exponent_sign`
     * - Bit 0 (`0b001`): `qualifier`
     *
     * \tparam algorithms Optional compile-time algorithm tags (`codevars::invert_code`).
     * \tparam TBitBuilder Bit-stream builder type providing `take_n(from, width, out)`.
     * \param builder Source bit builder to read from.
     * \param from Zero-based bit offset at which the 3-bit prefix begins.
     * \param[out] sign Receives the value sign bit (`true` if non-negative).
     * \param[out] exponent_sign Receives the exponent sign bit.
     * \param[out] qualifier Receives the category qualifier bit.
     * \return Number of bits consumed (always `3`).
     */
    template <auto ...algorithms, class TBitBuilder>
    inline size_t revert_sign_bits(const TBitBuilder& builder, size_t from, bool& sign, bool& exponent_sign, bool& qualifier)
    {
        using namespace codevars;

        unsigned num_sign{};
        constexpr size_t seq_bit_len = 3;
        builder.take_n(from, seq_bit_len, num_sign);
        if constexpr (check<invert_code>(algorithms...))
            num_sign = ~num_sign;
        sign = (num_sign & 0b100u);
        exponent_sign = (num_sign & 0b010u);
        qualifier = (num_sign & 0b001u);
        return seq_bit_len;
    }


    /**
     * \brief Decode an unsigned integer previously encoded with \ref golomb_code.
     *
     * Inspects the leading bit at `from` to determine whether the prefix unary run
     * consists of `1` bits (`sign == true`) or `0` bits (`sign == false`), counts its
     * length `seq_bit_len`, skips the stop bit, and extracts `seq_bit_len` payload bits
     * into `v`. If `seq_bit_len == 0`, sets `v = 0` and consumes `1` bit.
     *
     * \tparam TBitBuilder Bit-stream builder type providing `take_bit`, `sequence_width_1`,
     *         `sequence_width_0`, and `take_n`.
     * \tparam UInt Unsigned integral destination type (`std::unsigned_integral<UInt>`).
     * \param builder Source bit builder containing the encoded bit sequence.
     * \param from Zero-based bit offset at which the Golomb code begins.
     * \param[out] v Receives the decoded unsigned integer value. Note: `v` should be
     *               zero-initialized by the caller or this function because `BitBuilder::take_n`
     *               shifts existing bits in `v`.
     * \param[out] result_sign Optional pointer receiving the leading bit (`true` if prefix
     *                         starts with `1`, `false` if prefix starts with `0`).
     * \return Number of bits consumed from `builder` starting at `from`.
     */
    template <class TBitBuilder, class UInt>
        requires std::unsigned_integral<UInt>
    inline size_t revert_golomb_code(const TBitBuilder& builder, size_t from, UInt& v, bool* result_sign = nullptr)
    {
        using namespace codevars;
        const bool sign = builder.take_bit(from);
        size_t seq_bit_len = sign
            ? builder.sequence_width_1(from)
            : builder.sequence_width_0(from);
        if (result_sign)
            *result_sign = sign;
        if (seq_bit_len == 0) //detect 0 when no sign 
        {
            v = 0;
            return 1; // exact 1 bit for stop sequence
        }

        from += seq_bit_len;
        ++from; //skip stop-bit
        builder.take_n(from, seq_bit_len, v);
        return 2 * seq_bit_len + 1;
    }

    /**
     * \brief Decode a signed integer previously encoded with \ref golomb_code.
     *
     * Inspects the leading bit at `from` (`true` for non-negative, `false` for negative),
     * measures the unary prefix width `mantis_width`, skips the stop bit, and reads
     * `mantis_width` bits of magnitude. For negative codes (`!sign`), the extracted bits
     * are bitwise inverted and negated to reconstruct the original signed value.
     *
     * \tparam algorithms Optional compile-time algorithm tags.
     * \tparam TBitBuilder Bit-stream builder type providing `take_bit`, `sequence_width_1`,
     *         `sequence_width_0`, and `take_n`.
     * \tparam Int Signed integral destination type (`std::signed_integral<Int>`).
     * \param builder Source bit builder containing the encoded bit sequence.
     * \param from Zero-based bit offset at which the Golomb code begins.
     * \param[out] v Receives the decoded signed integer value.
     * \return Number of bits consumed from `builder` starting at `from` (`2 * mantis_width + 1`).
     */
    template <auto ... algorithms, class TBitBuilder, class Int>
        requires std::signed_integral<Int>
    inline size_t revert_golomb_code(const TBitBuilder& builder, size_t from, Int& v)
    {
        using namespace codevars;
        //take sign bit
        unsigned classifier = 0;
        size_t seq_bit_len = 0;
        bool sign = builder.take_bit(from + seq_bit_len);

        const auto mantis_width = sign
            ? builder.sequence_width_1(from + seq_bit_len)
            : builder.sequence_width_0(from + seq_bit_len)
            ;
        seq_bit_len += mantis_width + 1; // +1 -skip stop bit
        using local_unsigned_t = std::make_unsigned_t<Int>;
        local_unsigned_t mantis{};
        builder.take_n(from + seq_bit_len, mantis_width, mantis);
        if (!sign) //negative
        {
            const local_unsigned_t mask = mantis_width == std::numeric_limits<local_unsigned_t>::digits
                ? (std::numeric_limits<local_unsigned_t>::max()) //avoid UB on overflow
                : (local_unsigned_t{ 1 } << mantis_width) - 1;
            v = -std::bit_cast<Int>(mask ^ mantis);
        }
        else
            v = mantis;
        return seq_bit_len + mantis_width;
    }

    /**
     * \brief Lexicographical bit-stream encoder and decoder for IEEE-754 floating-point types.
     *
     * Encodes any floating-point value `T` (including `-NaN`, `-inf`, finite negatives,
     * `-0.0`, `+0.0`, finite positives, `+inf`, and `+NaN`) into a prefix-classified
     * bit stream so that bitwise lexicographical comparison matches `std::strong_order`:
     *
     * | 3-bit / 4-bit Prefix | Category |
     * |----------------------|----------|
     * | `0000`               | Negative NaN (`negative_nan_c`) |
     * | `0001`               | Negative infinity (`negative_inf_c`) |
     * | `001`                | Negative number, `|x| >= 1` (`nnpe_c`) |
     * | `010`                | Negative number, `0 < |x| < 1` (`nnne_c`) |
     * | `011`                | Negative zero (`negative_zero_c`) |
     * | `100`                | Positive zero (`positive_zero_c`) |
     * | `101`                | Positive number, `0 < x < 1` (`pnne_c`) |
     * | `110`                | Positive number, `x >= 1` (`pnpe_c`) |
     * | `1110`               | Positive infinity (`positive_inf_c`) |
     * | `1111`               | Positive NaN (`positive_nan_c`) |
     *
     * For finite non-zero numbers, the 3-bit category is followed by the Golomb-encoded
     * base-2 exponent (negated for negative numbers so ordering reverses properly) and the
     * normalized fractional mantissa in `[0.5, 1)` (bitwise inverted for negative numbers).
     *
     * \tparam T Floating-point type (`std::floating_point<T>`).
     */
    template <class T>
        requires std::floating_point<T>
    struct RealNumberPresentation
    {
        using num_defs_t = std::numeric_limits<T>;
        /**
         * \brief Discriminator for a fixed-prefix floating-point category or special value.
         */
        class Classifier
        {
        public:
            constexpr Classifier(unsigned value, unsigned width, T deflt) noexcept
                : _value(value)
                , _width(width)
                , _default(deflt)
            {
            }

            //constexpr auto operator <=> (const Classifier& other) const noexcept
            //{
            //    return _value <=> other._value;
            //}
            constexpr auto operator == (const Classifier& other) const noexcept
            {
                return _value == other._value;
            }


            constexpr unsigned value() const noexcept
            {
                return _value;
            }

            constexpr unsigned width() const noexcept
            {
                return _width;
            }

            constexpr T def() const noexcept
            {
                return _default;
            }

            /** @return true for negatives */
            constexpr bool sign() const noexcept
            {
                return !(0b100 & _value);
            }

            constexpr bool is_outlier() const noexcept
            {
                return _width == 4;
            }

        private:
            unsigned _value : 8;
            unsigned _width : 3;
            T _default = T{};
        };
        /**
         * \brief Negative NaN classifier (`0b0000`, 4 bits), ordered less than negative infinity.
         */
        constexpr inline static Classifier negative_nan_c = Classifier{ 0b0000u, 4, -num_defs_t::quiet_NaN() };
        /**
         * \brief Negative infinity classifier (`0b0001`, 4 bits).
         */
        constexpr inline static Classifier negative_inf_c = Classifier{ 0b0001u, 4, -num_defs_t::infinity() };
        /** \brief Negative number with magnitude >= 1 / positive exponent (`0b001`, 3 bits). */
        constexpr inline static Classifier nnpe_c = Classifier{ 0b001u, 3, -1.0 };
        /** \brief Negative number with magnitude < 1 / non-positive exponent (`0b010`, 3 bits). */
        constexpr inline static Classifier nnne_c = Classifier{ 0b010u, 3, -0.1 };
        /** \brief Negative zero `-0.0` classifier (`0b011`, 3 bits). */
        constexpr inline static Classifier negative_zero_c = Classifier{ 0b011u, 3, -T{ 0 } };

        /** \brief Positive zero `+0.0` classifier (`0b100`, 3 bits). */
        constexpr inline static Classifier positive_zero_c = Classifier{ 0b100u, 3, T{ 0 } };
        /** \brief Positive number with magnitude < 1 / non-positive exponent (`0b101`, 3 bits). */
        constexpr inline static Classifier pnne_c = Classifier{ 0b101u, 3, T{ 0.1 } };
        /** \brief Positive number with magnitude >= 1 / positive exponent (`0b110`, 3 bits). */
        constexpr inline static Classifier pnpe_c = Classifier{0b110u, 3, T{ 1.0 }};
        /**
         * \brief Positive infinity classifier (`0b1110`, 4 bits).
         */
        constexpr inline static Classifier positive_inf_c = Classifier{ 0b1110u, 4, num_defs_t::infinity() };
        /**
         * \brief Positive NaN classifier (`0b1111`, 4 bits), ordered greater than positive infinity.
         */
        constexpr inline static Classifier positive_nan_c = Classifier{ 0b1111u, 4, num_defs_t::quiet_NaN() };

        struct Decompose
        {
            Classifier _classifier;
            T _frac{};
            int _exp2{};
        };
        /** Match number to the one of classifiers describing it traits */
        constexpr static Decompose decompose(T x) noexcept
        {
            if (std::signbit(x))
            { //negatives
                if (T{ 0 } == x)
                    return Decompose{ negative_zero_c };
                //check for negative outliers
                if (std::isnan(x)) //the negative number that ever less than infinity
                    return Decompose{ negative_nan_c };
                if (std::isinf(x)) //negative infinity
                    return Decompose{ negative_inf_c };
                int exp2{};
                // Extract Mantissa and Exponent
                auto frac = std::frexp(x * T{ -1 }/*make abs*/, &exp2);

                return Decompose{
                    exp2 < 1 ? nnne_c : nnpe_c,
                    frac, 
                    exp2 * (-1) // revert exponent for negatives, so: (-0.1) > (-1)
                };
            }
            else
            { //positives
                if (T{ 0 } == x)
                    return Decompose{ positive_zero_c };
                //check for positive outliers
                if (std::isnan(x)) //the positive number that ever bigger than infinity
                    return Decompose{ positive_nan_c };
                if (std::isinf(x)) //negative infinity
                    return Decompose{ positive_inf_c };
                int exp2{};
                // Extract Mantissa and Exponent
                auto frac = std::frexp(x, &exp2);//in [0.5, 1)
                return Decompose{
                    (x < T{ 1 }) ? pnne_c : pnpe_c,
                    frac, exp2 };
            }
        }

        /**
         * \brief Decompose and append a floating-point value `x` into `builder` in lexicographical order.
         *
         * Handles signed zeros, infinities, and NaNs via fixed 3-bit/4-bit prefixes.
         * For finite non-zero values, extracts normalized mantissa in `[0.5, 1)` and binary
         * exponent via `std::frexp`, encodes the 3-bit category, Golomb-codes the signed exponent
         * (negated when `x < 0`), and appends up to `std::numeric_limits<T>::digits` mantissa
         * bits (bitwise inverted when `x < 0`).
         *
         * \tparam TBitBuilder Bit-stream builder type providing `append_uint`.
         * \param builder Target bit builder receiving the encoded representation.
         * \param x Floating-point value to encode.
         * \return Reference to `builder`.
         */
        template <class TBitBuilder>
        static TBitBuilder& to_lexicographic(TBitBuilder& builder, T x)
        {
            auto dec = decompose(x);
            builder.append_uint(dec._classifier.value(), dec._classifier.width());
            if (dec._classifier.is_outlier()
                || dec._classifier == negative_zero_c
                || dec._classifier == positive_zero_c)
                return builder;
            //already encoded exponent sign bit in the head 
            golomb_code(builder, dec._exp2);


            constexpr int upper_estimate_c = std::numeric_limits<T>::digits; //biggest possible size of mantis
            using mantisa_holder_t = std::uint8_t;
            constexpr int holder_bits_c = std::numeric_limits<mantisa_holder_t>::digits;

            unsigned i = 0;
            int consume_digits = 0; //will keep last entry value
            for (int rest_digits = upper_estimate_c; rest_digits > 0 && dec._frac > 0; ++i)
            {
                consume_digits = std::min(holder_bits_c, rest_digits);
                dec._frac = std::ldexp(dec._frac, consume_digits);
                mantisa_holder_t integer_part = static_cast<mantisa_holder_t>(dec._frac);
                // revert bits to keep positive val greater than negatives
                mantisa_holder_t mantissa = dec._classifier.sign()
                    ? static_cast<mantisa_holder_t>(~integer_part)
                    : integer_part;
                dec._frac -= integer_part;
                rest_digits -= consume_digits;
                builder.append_uint(mantissa, consume_digits);
            }

            return builder;
        }

        /**
         * \brief Reconstruct a floating-point value from a bit sequence previously created by \ref decompose.
         *
         * Reads the 3-bit (or 4-bit for infinities/NaNs) classifier prefix at bit offset `from`.
         * For finite non-zero numbers, decodes the Golomb-encoded exponent via \ref revert_golomb_code
         * and reads up to `std::numeric_limits<T>::digits` mantissa bits (un-inverting for negative
         * values), reconstructing `v` with `std::ldexp` and `std::copysign`.
         *
         * \tparam TBitBuilder Bit-stream builder type providing `size()`, `take_n`, `take_bit`,
         *         `sequence_width_1`, and `sequence_width_0`.
         * \param builder Source bit builder containing the encoded representation.
         * \param from Zero-based bit offset at which the encoded floating-point value begins.
         * \param[out] v Receives the decoded floating-point value (preserving `-0.0`, `+-inf`, `+-NaN`).
         * \return Number of bits consumed from `builder` starting at `from`.
         */
        template <class TBitBuilder>
        static size_t take_real(TBitBuilder& builder, size_t from, T& v)
        {
            using namespace codevars;

            bool is_positive{}, is_exp_positive{}, sign_qualifier{};
            size_t seq_bit_len = revert_sign_bits(builder, from, is_positive, is_exp_positive, sign_qualifier);
            if (is_positive && !is_exp_positive && !sign_qualifier)
            {
                v = 0;
                return seq_bit_len;
            }

            const int sign = is_positive ? 1 : -1;
            const int exp_sign = (is_exp_positive ? 1 : -1);
            //some bit-trick to distinct regular values from explicit_value
            const bool is_outlier = //(head & 0b011u) == 0 || (head & 0b011u) == 3;
                (!is_exp_positive && !sign_qualifier) || (is_exp_positive && sign_qualifier);

            if (is_outlier)
            {
                if (!is_positive && is_exp_positive && sign_qualifier)
                {
                    v = negative_zero_c.def();
                }
                else if (is_positive && !is_exp_positive && !sign_qualifier)
                {
                    v = positive_zero_c.def();
                }
                else //need 4 bits to recognize
                {
                    seq_bit_len = 4;
                    unsigned head{};
                    builder.take_n(from, seq_bit_len, head = 0);
                    constexpr static std::array<Classifier, 4> explicit_value{ //sorted!
                        negative_nan_c, negative_inf_c, positive_inf_c, positive_nan_c
                    };
                    for (const auto& x : explicit_value)
                        if (x.value() == head)
                        {
                            v = x.def();
                            break;
                        }
                }
                return seq_bit_len;
            }
            from += seq_bit_len;
            int exp_2;
            size_t bit_width = revert_golomb_code(builder, from, exp_2);
            exp_2 *= sign;

            // can number be zero?
            if (bit_width == 0)
            {
                v = std::copysign(T{ 0 }, static_cast<T>(sign)); //may recreate (-0.0)
                return seq_bit_len;
            }
            from += bit_width;
            seq_bit_len += bit_width;
            using mantissa_holder_t = std::uint8_t;
            constexpr int mantissa_digits_c = std::numeric_limits<T>::digits;
            constexpr size_t holder_bits_c = std::numeric_limits<mantissa_holder_t>::digits;
            constexpr size_t mantissa_byte_width = (mantissa_digits_c + holder_bits_c - 1) / holder_bits_c;
            std::array<T, mantissa_byte_width> mantissa{};
            size_t take = 0;
            size_t i = 0;
            for (; i < mantissa_byte_width && from < builder.size(); ++i)
            {
                take = std::min(holder_bits_c, builder.size() - from);
                unsigned u{};
                builder.take_n(from, take, u);
                if (!is_positive)
                { //invert only extracted bits, 
                    //no need to protect from `<<` overflow since `unsigned` wider than `mantissa_holder_t`
                    u ^= (1 << take) - 1;
                }
                mantissa[i] = static_cast<T>(u);
                from += take;
                seq_bit_len += take;
            }
            T frac{};
            // start from last
            for (; i > 0; --i)
            {
                frac += mantissa[i - 1];
                //last `take` from previous loop will be applied in the first order
                frac = std::ldexp(frac, -static_cast<int>(take));
                take = holder_bits_c;
            }
            frac = std::ldexp(frac, exp_2);
            v = std::copysign(frac, static_cast<T>(sign));

            return seq_bit_len;
        }
    };


    /** \brief Internal implementation helpers for lexicographical codecs. */
    namespace details
    {
        /**
         * \brief Compute the maximum of two or more arguments at compile time.
         *
         * \tparam T Type of the first two arguments.
         * \tparam Args Types of remaining arguments.
         * \param head First candidate value.
         * \param second Second candidate value.
         * \param tail Remaining candidate values.
         * \return Maximum value among all arguments.
         */
        template <typename T, typename... Args>
        constexpr decltype(auto) _mx(T&& head, T&& second, Args&&... tail)
        {
            if constexpr (sizeof ...(tail))
                // Unpacks the tail using a binary left fold expression
                return _mx(std::max(std::forward<T>(head), std::forward<T>(second)), std::forward<Args>(tail)...);
            else
                return std::max(std::forward<T>(head), std::forward<T>(second));
        }

    }


    /**
     * \brief Encode a floating-point value into `builder` for lexicographical comparison.
     *
     * Delegates to `RealNumberPresentation<T>::decompose(builder, t)` and, if `padding`
     * exceeds the encoded bit length, appends trailing pad bits (`1` bits when `t < 0`,
     * `0` bits otherwise) so that fixed-width or heterogeneous-type comparisons remain
     * lexicographically consistent (for example when encoding `std::variant` numeric types).
     *
     * \tparam T Floating-point type (`std::floating_point<T>`).
     * \tparam TBitBuilder Bit-stream builder type.
     * \param builder Target bit builder receiving the encoded bits.
     * \param t Floating-point value to encode.
     * \param padding Minimum total bit width to pad up to (0 disables padding).
     * \return Reference to `builder`.
     */
    template <class T, class TBitBuilder>
        requires std::floating_point<T>
    TBitBuilder& encode(TBitBuilder& builder, T t, size_t padding = 0)
    {
        using real_presentation_t = RealNumberPresentation<T>;
        const auto start_pos = builder.size();
        real_presentation_t::to_lexicographic(builder, t);
        if (auto effect_len = (builder.size() - start_pos); padding > effect_len)
        { // need pads at the end
            auto pad_bits = padding - effect_len;
            std::uint64_t mask = t < 0 ? std::numeric_limits<std::uint64_t>::max() : 0;
            builder.append_uint(mask, static_cast<std::uint_fast8_t>(pad_bits));
        }

        return builder;
    }

    /**
     * \brief Encode an integral value into `builder` in a format comparable with floating-point numbers.
     *
     * Writes:
     * 1. A 3-bit sign classifier via \ref encode_sign (`0b001` negative, `0b100` zero, `0b110` positive).
     * 2. A Golomb-coded pseudo-exponent `ln2 * sign` where `ln2 = std::bit_width(|v|)` so integers
     *    align in scale/exponent order with encoded floating-point values.
     * 3. The `ln2`-bit unsigned magnitude (bitwise inverted for negative values).
     * 4. Optional trailing pad bits up to `padding` bits of mantissa (`1` bits for negative values,
     *    `0` bits otherwise).
     *
     * \tparam Int Integral type (`std::integral<Int>`).
     * \tparam TBitBuilder Bit-stream builder type.
     * \param builder Target bit builder receiving the encoded bits.
     * \param v Integral value to encode.
     * \param padding Minimum bit width of the mantissa section to pad up to (0 disables padding).
     * \return Reference to `builder`.
     */
    template <class Int, class TBitBuilder>
        requires std::integral<Int>
    TBitBuilder& encode(TBitBuilder& builder, Int v, size_t padding = 0)
    {
        encode_sign(builder, v);
        using local_unsigned_t = std::make_unsigned_t<Int>;
        int sign = (v < 0 ? -1 : 1);
        //add value that plays role of exponent for real numbers (not needed for restore, but crucial to compare with other values)
        local_unsigned_t mantissa = static_cast<local_unsigned_t>(v * sign);
        int exp = std::bit_width(mantissa);
        int ln2 = exp;
        //if (mantissa > 0)
        //    ln2 += 1;
        golomb_code(builder, ln2 * sign);
        const auto start_pos = builder.size();
        builder.append_uint(
            static_cast<local_unsigned_t>(sign < 0 ? ~mantissa : mantissa), exp);

        if (auto effect_len = (builder.size() - start_pos); padding > effect_len)
        { // need pads at the end
            auto pad_bits = padding - effect_len;
            std::uint64_t mask = sign < 0 ? std::numeric_limits<std::uint64_t>::max() : 0;
            builder.append_uint(mask, static_cast<std::uint_fast8_t>(pad_bits));
        }
        return builder;
        //return encode(builder, static_cast<float>(v));
    }

    /**
     * \brief Encode any arithmetic alternative held in a `std::variant` with unified padding.
     *
     * Computes `max_pad` as the maximum `std::numeric_limits<Tx>::digits` across all variant
     * alternatives `Tx...` and encodes the active value via `encode(builder, num, max_pad)`.
     * This guarantees that heterogeneous values (such as `int`, `unsigned`, `float`, `double`,
     * and `long double`) can be compared directly using raw bit-string ordering.
     *
     * \tparam Tx Alternative numeric types of the `std::variant`.
     * \tparam TBitBuilder Bit-stream builder type.
     * \param builder Target bit builder receiving the encoded bits.
     * \param v Variant holding the numeric value to encode.
     * \return Reference to `builder`.
     */
    template<class ...Tx, class TBitBuilder>
    TBitBuilder& encode(TBitBuilder& builder, const std::variant<Tx...>& v)
    {
        constexpr auto max_pad = details::_mx(std::numeric_limits<Tx>::digits...);
        //static_assert(std::is_arithmetic_v<Tx> && ...);
        std::visit([&](auto num) {
            encode(builder, num, max_pad);
            }, v);
        return builder;
    }

    /**
     * \brief Decode an integral value from `builder` starting at bit offset `from`.
     *
     * Reads the 3-bit sign prefix via \ref revert_sign_bits, consumes the Golomb-encoded
     * exponent field via \ref revert_golomb_code, and decodes the trailing Golomb-coded
     * integer value into `t` via \ref revert_golomb_code.
     *
     * \tparam TBitBuilder Bit-stream builder type.
     * \tparam T Integral destination type (`std::integral<T>`).
     * \param builder Source bit builder containing the encoded bit sequence.
     * \param[out] t Receives the decoded integral value.
     * \param from Zero-based bit offset at which decoding begins (default `0`).
     * \return Total number of bits consumed from `builder` starting at `from`.
     */
    template <class TBitBuilder, class T>
        requires std::integral<T>
    size_t decode(const TBitBuilder& builder, T& t, size_t from = 0)
    {
        bool sign{}, exponent_sign{}, qualifier{};
        size_t off = revert_sign_bits(
            builder, from, sign, exponent_sign, qualifier);
        int exponent{}; //will ignore this
        off += revert_golomb_code(builder, from + off, exponent);
        return off + revert_golomb_code(builder, from + off, t);
    }

    /**
     * \brief Decode a floating-point value from `builder` starting at bit offset `from`.
     *
     * Delegates to `RealNumberPresentation<T>::take_real(builder, from, t)`.
     *
     * \tparam TBitBuilder Bit-stream builder type.
     * \tparam T Floating-point destination type (`std::floating_point<T>`).
     * \param builder Source bit builder containing the encoded bit sequence.
     * \param[out] t Receives the decoded floating-point value.
     * \param from Zero-based bit offset at which decoding begins (default `0`).
     * \return Total number of bits consumed from `builder` starting at `from`.
     */
    template <class TBitBuilder, class T>
        requires std::floating_point<T>
    size_t decode(TBitBuilder& builder, T& t, size_t from = 0)
    {
        using real_presentation_t = RealNumberPresentation<T>;
        return real_presentation_t::take_real(builder, from, t);
    }

}//ns:OP::lexico

#endif //_OP_LEXICO_LEXCODEC__H_