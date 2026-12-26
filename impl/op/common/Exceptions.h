#ifndef _OP_TR_EXCEPTIONS__H
#define _OP_TR_EXCEPTIONS__H

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#include <exception>
#include <string>
#include <sstream>
#include <shared_mutex>
#include <unordered_map>
#include <functional>

namespace OP
{
    enum ErrorCode
    {
        ec_no_error = 0,
        ec_category = 0x1000
    };

    /**
    * \brief Provide the extendable by developer bridge between error codes and human readable error explanation.
    *
    *  ErrorCode logically splits into an error category `(developer provided as ec_category  * my_category)` and 
    *  a specific error value (in range 1..0xfff). The class ErrorDecoderRegistry allows register callback with category 
    *  to discover error explanation string.
    *  From development perspective this class is a singleton.
    *
    */
    struct ErrorDecoderRegistry
    {
        static ErrorDecoderRegistry& instance() noexcept
        {
            static ErrorDecoderRegistry _instance = {};
            return _instance;
        }
    
        /** \brief For the error category `category` register callback that will be used to resolve human readable 
        *   definition of error by the error code.
        *
        *   \param category - error category that will encode your errors. It should follow `my_error_category * OP::ec_category` formula. 
        *       For example if you need define 3 error codes create enum as follow \code
        *           enum MyErrorCodes{
        *               category = 5 * OP::ec_category,
        *               my_error_1, //aka 0x50001
        *               my_error_2, //aka 0x50002
        *               my_error_3 //aka 0x50003
        *           };
        *       \endcode
        *       There 5 is a category.
        *   \throws std::runtime_error on category duplicate.
        */
        template <class F>
        [[maybe_unused]] bool register_error_category(unsigned category, F callback)
        {
            std::unique_lock guard(_registered_categories_acc);
            auto [prev, succ] = _registered_categories.try_emplace(category, callback_t(std::move(callback)));
            if(!succ)
            {
                std::ostringstream os;
                os << "Error category 0x" << std::hex << category << " is already registered";
                throw std::runtime_error(os.str().c_str());
            }
            return true;
        }

        /** \brief take text description by error_code.
        *
        *   \param error_code - constant in form of `error_category * OP::ec_category + internal_error_code`. 
        *       Where error_category previously registered by #register_error_category method.
        *   \param extra_args - optional arguments that will be appended one by one to the result string. Internally
        *       it uses std::ostringstream, so argument can be anything what support `<<` operator, including primitives
        *       or iomanip patterns like `std::hex`, `std::setfill`...
        */
        template <class ...Tx>
        std::string format_error(unsigned error_code, const Tx&...extra_args) const
        {
            //extract error category
            const unsigned category = error_code / ec_category;
            std::ostringstream os;

            std::ios_base::fmtflags old_flags( os.flags() );
            os << "(0x" << std::hex << std::setw(8) << std::setfill('0') << error_code << ") ";
            os.flags(old_flags);

            std::shared_lock ro_guard(_registered_categories_acc);
            auto found = _registered_categories.find(category);
            if( found != _registered_categories.end() )
                os << found->second(error_code) << ".";
            ro_guard.unlock();

            // optional additional args
            ((os << extra_args), ...);

            return os.str();
        }

    private:
        ErrorDecoderRegistry() = default;
        ErrorDecoderRegistry(const ErrorDecoderRegistry&) = delete;
        ErrorDecoderRegistry(ErrorDecoderRegistry&&) = delete;

        using callback_t = std::function<std::string(unsigned)>;

        std::unordered_map<unsigned, callback_t> _registered_categories;
        mutable std::shared_mutex _registered_categories_acc;
    };

    /**
    * \brief General exception type for the entire OP library.
    *
    * This exception inherits from `std::logic_error` to allow seamless integration
    * with standard C++ error-handling mechanisms.
    *
    * Each Exception instance carries an error code that is logically split into
    * an error category and a specific error value. Optionally, the error code can
    * be translated into a human-readable string using `ErrorDecoderRegistry`.
    */
    struct Exception : public std::exception
    {
        /**
         * \brief Construct an OP::Exception from an error code and optional explanatory arguments.
         *
         * \param code Constant error code. It is recommended to compose this value as
         *        `error_category * OP::ec_category + internal_error_code`. In this case,
         *        the implementation attempts to resolve the error category via a
         *        callback registered in `ErrorDecoderRegistry::register_error_category`
         *        and translate the code into a human-readable description.
         *
         * \param opt_args Optional additional arguments that are appended sequentially
         *        to the resulting exception message.
         */
        template <class ... Tx>
        explicit Exception(unsigned code, const Tx& ...opt_args)
            : _code(code)
            , _error_text(ErrorDecoderRegistry::instance().format_error(code, opt_args...))
        {
        }

        unsigned code() const
        {
            return _code;
        }

        virtual const char* what() const noexcept override 
        {
            return _error_text.c_str();
        }

    private: 
        unsigned _code;
        std::string _error_text;
    };

    template <class T, class E = std::exception>
    struct ValueOrException
    {
        using value_t = std::variant<T, E>;

        template <class U>
        explicit ValueOrException(U&& content)
            : _content_holder(std::forward<U>(content))
        {
        }

        const T& operator*() const
        {
            if (std::holds_alternative<E>(_content_holder))
                throw std::get<E>(_content_holder);

            return *std::get_if<T>(&_content_holder);
        }

        T& operator*()
        {
            if(std::holds_alternative<E>(_content_holder))
                throw std::get<E>(_content_holder);

            return *std::get_if<T>(&_content_holder);
        }
        
        constexpr bool has_exception() const noexcept
        {
            return std::holds_alternative<E>(_content_holder);
        }

        /** 
        * \throws Throws std::bad_variant_access if has_exception() == false.
        */
        const E& exception() const
        {
            return std::get<E>(_content_holder);
        }

    private:
        value_t _content_holder;
    };

} //ns:OP


#endif //_OP_TR_EXCEPTIONS__H
