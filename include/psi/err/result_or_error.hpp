////////////////////////////////////////////////////////////////////////////////
///
/// \file result_or_error.hpp
/// -------------------------
///
/// Copyright (c) Domagoj Saric 2015 - 2024.
///
/// Use, modification and distribution is subject to the
/// Boost Software License, Version 1.0.
/// (See accompanying file LICENSE_1_0.txt or copy at
/// http://www.boost.org/LICENSE_1_0.txt)
///
/// For more information, see http://www.boost.org
///
////////////////////////////////////////////////////////////////////////////////
//------------------------------------------------------------------------------
#pragma once
//------------------------------------------------------------------------------
#include "exceptions.hpp"

#include <boost/assert.hpp>
#include <boost/config_ex.hpp>

#include <type_traits>
#include <utility>
//------------------------------------------------------------------------------
namespace psi::err
{
//------------------------------------------------------------------------------

#ifdef NDEBUG
#   define PSI_RELEASE_FORCEINLINE BOOST_FORCEINLINE
#else
#   define PSI_RELEASE_FORCEINLINE
#endif

// Compiler-specific attributes, only where the compiler knows them (an unknown attribute is a
// warning, an error under -Werror).
#if defined( __has_cpp_attribute ) && __has_cpp_attribute( clang::trivial_abi )
#   define PSI_ERR_TRIVIAL_ABI clang::trivial_abi
#else
#   define PSI_ERR_TRIVIAL_ABI
#endif
#if defined( __has_cpp_attribute ) && __has_cpp_attribute( gnu::pure )
#   define PSI_ERR_PURE [[ gnu::pure ]]
#else
#   define PSI_ERR_PURE
#endif

struct no_err_t {};
inline no_err_t constexpr no_err    = {};
inline no_err_t constexpr success   = {};
inline no_err_t constexpr succeeded = {};

struct an_err_t {};
inline an_err_t constexpr an_err  = {};
inline an_err_t constexpr failure = {};
inline an_err_t constexpr failed  = {};


template <class Result, class Error>
bool constexpr compressed_result_error_variant
{
    std::is_empty_v                <Error       > &&
    std::is_convertible_v          <Result, bool> &&
    std::is_default_constructible_v<Result      > &&
    !std::is_fundamental_v         <Result      >    // 'fundamentals' implicitly convert to bool for all of their values so we have to exclude them
}; //...mrmlj...todo/track std::is_explicitly_convertible


////////////////////////////////////////////////////////////////////////////////
///
/// \class result_or_error
///
/// \brief A discriminated union of a possible Result object or a possible
/// Error object
///
////////////////////////////////////////////////////////////////////////////////

template <class Result, class Error>
class fallible_result;

namespace detail
{
    // How directly a Source initialises T:
    //  0 - it is a T,
    //  1 - it converts implicitly to a T,
    //  2 - only direct-initialisation works (explicit constructors, C++20 parenthesised
    //      aggregate initialisation: Failure{ int, char const * } is constructible from an int),
    //  3 - it does not initialise a T.
    template <typename T, typename Source>
    int constexpr init_rank
    {
        !std::is_constructible_v<T, Source>            ? 3 :
         std::is_same_v<std::remove_cvref_t<Source>, T> ? 0 :
         std::is_convertible_v<Source, T>               ? 1 : 2
    };

    // A Source becomes the Result or the Error by the better match; when both match equally
    // well the constructors are ambiguous and the call is ill-formed.
    // A fallible_result is neither: it is the result_or_error itself (see moved_fallible_result).
    template <typename Result, typename Error, typename Source>
    concept initialises_result = !std::is_same_v<std::remove_cvref_t<Source>, fallible_result<Result, Error>> && init_rank<Result, Source> < 3 && init_rank<Result, Source> <= init_rank<Error , Source>;
    template <typename Result, typename Error, typename Source>
    concept initialises_error  = !std::is_same_v<std::remove_cvref_t<Source>, fallible_result<Result, Error>> && init_rank<Error , Source> < 3 && init_rank<Error , Source> <= init_rank<Result, Source>;

    // The returned fallible_result, an rvalue, from which a result_or_error object is made by
    // moving the result or the error out of it. Only that exact type: nothing converts to it.
    template <typename Source, typename Result, typename Error>
    concept moved_fallible_result = std::is_same_v<Source, fallible_result<Result, Error>>;

    // Marks a result as inspected when the scope is left, also when an exception leaves it.
    // A fallible_result that throws its error is still alive while the exception leaves the
    // caller, so its destructor runs as an unwind cleanup there. The function that throws may
    // have changed the object as far as the compiler can tell, so without this the whole
    // destructor check is emitted as a landing pad in every such caller. With the flag set on
    // the way out the compiler sees that the destructor has nothing left to do.
    struct inspected_on_scope_exit
    {
        bool & inspected;
        ~inspected_on_scope_exit() noexcept { inspected = true; }
    };
} // namespace detail

template <class Result, class Error>
class [[ nodiscard, PSI_ERR_TRIVIAL_ABI ]] result_or_error
{
public:
    /// \note Be liberal with the constructor argument type in order to allow
    /// emplacement/eliminate an intermediate move constructor call (as it can
    /// actually be nontrivial, e.g. classes w/ SBO).
    ///                                       (18.05.2015.) (Domagoj Saric)
    /// \todo Consider adding a runtime check to the 'successful'/Result
    /// constructor for Results convertible to bool (assuming this constitutes a
    /// 'validity' check) i.e. don't assume succeeded_ = true if the 'from
    /// result' constructor is invoked.
    ///                                       (17.02.2016.) (Domagoj Saric)
    // todo: variadic arguments
    template <typename Source> requires detail::initialises_result<Result, Error, Source &&>                                result_or_error( Source && __restrict result ) noexcept( std::is_nothrow_constructible_v<Result, Source &&> ) : result_( std::forward<Source>( result ) ), succeeded_( true  ), inspected_( false ) {}
    template <typename Source> requires detail::initialises_error <Result, Error, Source &&> BOOST_ATTRIBUTES( BOOST_COLD ) result_or_error( Source && __restrict error  ) noexcept( std::is_nothrow_constructible_v<Error , Source &&> ) : error_ ( std::forward<Source>( error  ) ), succeeded_( false ), inspected_( false ) {}

    result_or_error( Result && result ) : result_( std::forward< Result >( result ) ), succeeded_( true  ), inspected_( false ) {}
    result_or_error( Error  && error  ) : error_ ( std::forward< Error  >( error  ) ), succeeded_( false ), inspected_( false ) {}
    template <detail::moved_fallible_result<Result, Error> Source>
    result_or_error( Source && fallible ) noexcept( std::is_nothrow_move_constructible_v<Result> && std::is_nothrow_move_constructible_v<Error> ) : result_or_error( static_cast<result_or_error &&>( fallible ) ) {}
    result_or_error( result_or_error const & ) = delete;

BOOST_OPTIMIZE_FOR_SIZE_BEGIN()
    BOOST_ATTRIBUTES( BOOST_MINSIZE )
    ~result_or_error() noexcept( std::is_nothrow_destructible_v<Result> && std::is_nothrow_destructible_v<Error> )
    {
        /// \note This assertion is too naive: multiple result_or_error
        /// instances have to be supported (and allow early function exist after
        /// only one instance is expected and found as failed).
        ///                                   (05.01.2016.) (Domagoj Saric)
        /// \todo Move the fallible_result_sanitizer logic 'up here' (and find
        /// a way to) handle (ensure at least one inspected instance on scope
        /// exit) both types.
        /// This is problematic because the user might be using other forms of
        /// error handling or similar logic that would cause an early function
        /// exit (before the saved result_or_errors are inspected). Relying on
        /// [[ nodiscard ]] to flag these/remaining cases.
        ///                                   (05.01.2016.) (Domagoj Saric)
        //BOOST_ASSERT_MSG( inspected(), "Ignored error return code." );
        if ( BOOST_LIKELY( succeeded_ ) ) result_.~Result();
        else                              error_ .~Error ();
    };
BOOST_OPTIMIZE_FOR_SIZE_END()

    // See the note for propagate in fallible_result. For result_or_error the
    // unexpected/buggy behaviour NRVO may manifest is:
    //  - failure to get an assertion failure that you forgot to inspect the
    //    state of the result before calling result() or error() getters
    //  - throw_if_uninspected_error() might not throw when it should
    result_or_error propagate() noexcept( std::is_nothrow_move_constructible_v<Result> ) { return std::move( *this ); }

    fallible_result<Result, Error> as_fallible_result() noexcept( std::is_nothrow_move_constructible_v<Result> ) { return { std::move( *this ) }; }

    Error  const & error () const noexcept { BOOST_ASSERT_MSG( inspected(), "Using a result_or_error w/o prior inspection" ); BOOST_ASSERT_MSG( !succeeded_, "Querying the error of a succeeded operation." ); return error_ ; }
    Result       & result()       noexcept { BOOST_ASSERT_MSG( inspected(), "Using a result_or_error w/o prior inspection" ); BOOST_ASSERT_MSG(  succeeded_, "Querying the result of a failed operation."   ); return result_; }
    Result const & result() const noexcept { return const_cast<result_or_error &>( *this ).result(); }

    Result       && operator *  ()       && noexcept { return std::move     ( result() ); }
    Result       &  operator *  ()       &  noexcept { return                 result()  ; }
    Result const &  operator *  () const &  noexcept { return                 result()  ; }
    Result       *  operator -> ()          noexcept { return std::addressof( result() ); }
    Result const *  operator -> () const    noexcept { return std::addressof( result() ); }

    /// \note Automatic to-Result conversion makes it too easy to forget to
    /// first inspect the returned value for success.
    ///                                       (11.04.2017.) (Domagoj Saric)
    //operator Result       & ()       noexcept { return result(); }
    //operator Result const & () const noexcept { return result(); }

    // inspected() only reads; succeeded() writes inspected_ so it must not be declared pure.
    PSI_ERR_PURE      bool inspected() BOOST_RESTRICTED_THIS const noexcept {                    return BOOST_LIKELY( inspected_ ); }
                      bool succeeded() BOOST_RESTRICTED_THIS const noexcept { inspected_ = true; return BOOST_LIKELY( succeeded_ ); }
    explicit operator bool          () BOOST_RESTRICTED_THIS const noexcept {                    return succeeded()               ; }

    // Not BOOST_ASSUME( succeeded() ): succeeded() writes inspected_, and an assumption that
    // has a side effect is discarded by the compiler (-Wassume).
    Result && assume_succeeded() && noexcept { inspected_ = true; BOOST_ASSUME( succeeded_ ); return std::move( result() ); }

BOOST_OPTIMIZE_FOR_SIZE_BEGIN()

    BOOST_ATTRIBUTES( BOOST_MINSIZE )
    void throw_if_error() BOOST_RESTRICTED_THIS
    {
        //BOOST_ASSERT( !std::uncaught_exceptions() );
        if ( BOOST_LIKELY( succeeded_ ) )
        {
            inspected_ = true;
            // True on every path that returns: asserted in Debug builds, free otherwise.
            BOOST_ASSUME( inspected_ );
            BOOST_ASSUME( succeeded_ );
            return;
        }
        detail::inspected_on_scope_exit const mark{ inspected_ };
        throw_stored_error();
    }
    // The succeeded flag is tested first: a caller that has just branched on it (a conversion
    // to the Result) then needs no second test. The test carries no likelihood hint: it would
    // stay on the branch of a caller that tests succeeded() itself and keep that branch from
    // becoming a conditional move.
    BOOST_ATTRIBUTES( BOOST_MINSIZE ) PSI_RELEASE_FORCEINLINE
    void throw_if_uninspected_error() BOOST_RESTRICTED_THIS
    {
        if ( !succeeded_ && !inspected_ )
            throw_if_error();
        inspected_ = true;
        BOOST_ASSUME( inspected_ );
    }

    [[noreturn]] BOOST_ATTRIBUTES( BOOST_COLD )
    void throw_error() BOOST_RESTRICTED_THIS
    {
        BOOST_ASSERT( !succeeded() );
        //BOOST_ASSERT( !std::uncaught_exceptions() );
        // Cast away the effective restrict qualifier from the error_ (causing
        // compilation errors).
        make_and_throw_exception( std::move( const_cast<Error &>( error_ ) ) );
    }

    BOOST_ATTRIBUTES( BOOST_COLD )
    std::exception_ptr make_exception_ptr() noexcept
    {
        // http://en.cppreference.com/w/cpp/error/exception_ptr
        BOOST_ASSERT( !succeeded() );
        BOOST_ASSERT( !std::uncaught_exceptions() );
        return make_exception_ptr( std::move( error_ ) );
    }
BOOST_OPTIMIZE_FOR_SIZE_END()

private:
    // An Error that travels in registers together with the rest of the result is handed to the
    // function that throws by value: the result then need not be in memory only to be thrown.
    [[ noreturn ]] BOOST_ATTRIBUTES( BOOST_COLD ) BOOST_NOINLINE
    static void throw_copy( Error error ) { make_and_throw_exception( std::move( error ) ); }

    [[ noreturn ]] BOOST_FORCEINLINE
    void throw_stored_error() BOOST_RESTRICTED_THIS
    {
        if constexpr ( std::is_trivially_copyable_v<Error> && sizeof( result_or_error ) <= 2 * sizeof( void * ) )
            throw_copy( error_ );
        else
            throw_error();
    }

protected:
    result_or_error( result_or_error && __restrict other )
        noexcept
        (
            std::is_nothrow_move_constructible_v<Result> &&
            std::is_nothrow_move_constructible_v<Error >
        )
        : succeeded_( other.succeeded_ ), inspected_( false )
    {
        // A result_or_error made from a returned fallible_result leaves that temporary inspected, so it does not throw.
        other.inspected_ = true;
        /// \note MSVC14 still cannot 'see through' placement new and inserts
        /// braindead branching code so we help it with assume statements.
        ///                                   (18.05.2015.) (Domagoj Saric)
        if ( BOOST_LIKELY( succeeded_ ) )
        {
            auto * __restrict const ptr( new ( &result_ ) Result( std::move( other.result_ ) ) );
            BOOST_ASSUME( ptr              );
            BOOST_ASSUME( other.succeeded_ );
        }
        else
        {
            auto * __restrict const ptr( new ( &error_  ) Error ( std::move( other.error_  ) ) );
            BOOST_ASSUME( ptr               );
            BOOST_ASSUME( !other.succeeded_ );
        }
        BOOST_ASSUME( this->inspected_ == false );
        BOOST_ASSUME( other.inspected_ == true  );
    }

private: friend class fallible_result<Result, Error>;
#ifdef BOOST_MSVC
    #pragma warning( push )
    #pragma warning( disable : 4510 ) // Default constructor was implicitly defined as deleted.
    #pragma warning( disable : 4624 ) // Destructor was implicitly defined as deleted because a base class destructor is inaccessible or deleted.
#endif // BOOST_MSVC
    union
    {
        Result result_;
        Error  error_ ;
    };
#ifdef BOOST_MSVC
    #pragma warning( pop )
#endif // BOOST_MSVC

    // The flags follow the payload so that the payload starts at the object's address.
protected:
            bool succeeded_;
    mutable bool inspected_;
}; // class result_or_error


////////////////////////////////////////////////////////////////////////////////
///
/// 'compressed' result_or_error specialisation for:
/// - default-constructible Results with operator bool AND
/// - empty Errors.
///
////////////////////////////////////////////////////////////////////////////////

template <class Result, class Error>
requires compressed_result_error_variant<Result, Error>
class [[ nodiscard, PSI_ERR_TRIVIAL_ABI ]] result_or_error<Result, Error>
{
public:
    template <typename Source>
    requires( !std::is_same_v<std::remove_cvref_t<Source>, fallible_result<Result, Error>> )
    result_or_error( Source && result ) noexcept( std::is_nothrow_constructible_v<Result, Source &&> )
        :
        result_{ std::forward<Source>( result ) }, inspected_{ false }
    {}
    template <detail::moved_fallible_result<Result, Error> Source>
    result_or_error( Source && fallible ) noexcept( std::is_nothrow_move_constructible_v<Result> ) : result_or_error( static_cast<result_or_error &&>( fallible ) ) {}
    result_or_error( result_or_error const & ) = delete;

#if 0 // disabled
    ~result_or_error() noexcept { BOOST_ASSERT_MSG( inspected(), "Ignored error return code." ); };
#endif

    result_or_error propagate() noexcept( std::is_nothrow_move_constructible_v<Result> ) { return std::move( *this ); }

    fallible_result<Result, Error> as_fallible_result() noexcept( std::is_nothrow_move_constructible_v<Result> ) { return { std::move( *this ) }; }

    Result       && operator *  ()       && noexcept { return std::move     ( result() ); }
    Result       &  operator *  ()       &  noexcept { return                 result()  ; }
    Result const &  operator *  () const &  noexcept { return                 result()  ; }
    Result       *  operator -> ()          noexcept { return std::addressof( result() ); }
    Result const *  operator -> () const    noexcept { return std::addressof( result() ); }

    BOOST_ATTRIBUTES( BOOST_COLD )
    Error          error () const noexcept { BOOST_ASSERT_MSG( inspected() && !*this, "Querying the error of a (possibly) succeeded operation." ); return Error(); }
    Result       & result()       noexcept { BOOST_ASSERT_MSG( inspected() &&  *this, "Querying the result of a (possibly) failed operation."   ); return result_; }
    Result const & result() const noexcept { return const_cast<result_or_error &>( *this ).result(); }

    PSI_ERR_PURE      bool inspected() const noexcept {                    return BOOST_LIKELY(                    inspected_ ); }
                      bool succeeded() const noexcept { inspected_ = true; return BOOST_LIKELY( static_cast<bool>( result_ )  ); }
    explicit operator bool          () const noexcept {                    return succeeded()                                  ; }

    // An assumption cannot call Result's operator bool (clang discards it as side-effecting).
    Result && assume_succeeded() && noexcept { inspected_ = true; if ( !static_cast<bool>( result_ ) ) BOOST_UNREACHABLE(); return std::move( result() ); }

    BOOST_OPTIMIZE_FOR_SIZE_BEGIN()
#ifndef BOOST_NO_EXCEPTIONS //...mrmlj...kill this duplication with the unspecialized template...
    BOOST_ATTRIBUTES( BOOST_MINSIZE )
    void throw_if_error()
    {
        //BOOST_ASSERT( !std::uncaught_exceptions() );
        if ( BOOST_LIKELY( static_cast<bool>( result_ ) ) )
        {
            inspected_ = true;
            BOOST_ASSUME( inspected_ );
            return;
        }
        detail::inspected_on_scope_exit const mark{ inspected_ };
        throw_default_error();
    }

    PSI_RELEASE_FORCEINLINE
    void throw_if_uninspected_error() noexcept( false )
    {
        if ( !static_cast<bool>( result_ ) && !inspected_ )
            throw_if_error();
        inspected_ = true;
        BOOST_ASSUME( inspected_ );
    }

    BOOST_ATTRIBUTES( BOOST_COLD )
    void throw_error()
    {
        BOOST_ASSERT( !succeeded() );
        //BOOST_ASSERT( !std::uncaught_exceptions() );
        throw_default_error();
    }
#endif // BOOST_NO_EXCEPTIONS

    BOOST_ATTRIBUTES( BOOST_COLD )
    std::exception_ptr make_exception_ptr()
    {
        BOOST_ASSERT( !succeeded() );
        BOOST_ASSERT( !std::uncaught_exceptions() );
        return make_exception_ptr( error() );
    }
    BOOST_OPTIMIZE_FOR_SIZE_END()

private:
    // The Error is empty, so the function that throws it does not need the result.
    BOOST_ATTRIBUTES( BOOST_COLD ) BOOST_NOINLINE
    static void throw_default_error() { detail::conditional_throw( Error() ); }

protected:
    result_or_error( result_or_error && __restrict other  ) noexcept( std::is_nothrow_move_constructible_v<Result> )
        :
        result_   { std::move( other.result_ ) },
        inspected_{ false                      }
    {
        other.inspected_ = true;
        BOOST_ASSUME( this->inspected_ == false );
        BOOST_ASSUME( other.inspected_ == true  );
    }

private: friend class fallible_result<Result, Error>;
    Result result_;

protected:
    mutable bool inspected_;
}; // class result_or_error 'compressed' specialisation


////////////////////////////////////////////////////////////////////////////////
///
/// result_or_error<void, Error> specialization for void-return functions.
///
////////////////////////////////////////////////////////////////////////////////

template <class Error>
using void_or_error = result_or_error<void, Error>;

template <class Error>
class [[ nodiscard, PSI_ERR_TRIVIAL_ABI ]] result_or_error<void, Error>
{
public:
    template <typename Source>
    requires( !std::is_same_v<std::remove_cvref_t<Source>, fallible_result<void, Error>> )
    BOOST_ATTRIBUTES( BOOST_COLD )
    result_or_error( Source && __restrict error )
        noexcept( std::is_nothrow_constructible_v<Error, Source &&> )
        : 
        error_{ std::forward<Source>( error ) }, succeeded_{ false }, inspected_{ false } 
    {}
    result_or_error( no_err_t ) noexcept : succeeded_{ true }, inspected_{ false } {}
    template <detail::moved_fallible_result<void, Error> Source>
    result_or_error( Source && fallible ) noexcept( std::is_nothrow_move_constructible_v<Error> ) : result_or_error( static_cast<result_or_error &&>( fallible ) ) {}
    result_or_error( result_or_error const & ) = delete;
    BOOST_ATTRIBUTES( BOOST_MINSIZE )
    ~result_or_error() noexcept( std::is_nothrow_destructible_v<Error> )
    {
        /** @note
         * See above implementation note for generic version.
         *                            (02.02.2018.) (Nenad Miksa)
         */
        // BOOST_ASSERT_MSG( inspected(), "Ignored (error) return value." );
        if ( !succeeded_ ) [[ unlikely ]]
            error_.~Error();
    };

    result_or_error              propagate         () noexcept( std::is_nothrow_move_constructible_v<Error> ) { return   std::move( *this )  ; }
    fallible_result<void, Error> as_fallible_result() noexcept( std::is_nothrow_move_constructible_v<Error> ) { return { std::move( *this ) }; }

    BOOST_ATTRIBUTES( BOOST_COLD )
    Error const & error() const noexcept { BOOST_ASSERT_MSG( inspected() && !*this, "Querying the error of a (possibly) succeeded operation." ); return error_; }

    PSI_ERR_PURE      bool inspected() const noexcept {                    return BOOST_LIKELY( inspected_ ); }
                      bool succeeded() const noexcept { inspected_ = true; return BOOST_LIKELY( succeeded_ ); }
    explicit operator bool          () const noexcept {                    return succeeded()               ; }

    void assume_succeeded() && noexcept { inspected_ = true; BOOST_ASSUME( succeeded_ ); }

BOOST_OPTIMIZE_FOR_SIZE_BEGIN()
#ifndef BOOST_NO_EXCEPTIONS //...mrmlj...kill this duplication...
    BOOST_ATTRIBUTES( BOOST_MINSIZE )
    void throw_if_error()
    {
        if ( BOOST_LIKELY( succeeded_ ) )
        {
            inspected_ = true;
            BOOST_ASSUME( inspected_ );
            return;
        }
        detail::inspected_on_scope_exit const mark{ inspected_ };
        throw_stored_error();
    }

    PSI_RELEASE_FORCEINLINE
    void throw_if_uninspected_error() noexcept( false )
    {
        if ( !succeeded_ && !inspected_ )
            throw_if_error();
        inspected_ = true;
        BOOST_ASSUME( inspected_ );
    }

    [[ noreturn ]] BOOST_ATTRIBUTES( BOOST_COLD )
    void throw_error() noexcept( false )
    {
        BOOST_ASSERT( !succeeded() );
        BOOST_ASSERT( !std::uncaught_exceptions() );
        make_and_throw_exception( error() );
    }
#endif // BOOST_NO_EXCEPTIONS

    BOOST_ATTRIBUTES( BOOST_COLD )
    std::exception_ptr make_exception_ptr()
    {
        BOOST_ASSERT( !succeeded() );
        BOOST_ASSERT( !std::uncaught_exceptions() );
        return make_exception_ptr( error() );
    }
BOOST_OPTIMIZE_FOR_SIZE_END()

private:
    // See the generic version.
    [[ noreturn ]] BOOST_ATTRIBUTES( BOOST_COLD ) BOOST_NOINLINE
    static void throw_copy( Error error ) { make_and_throw_exception( std::move( error ) ); }

    [[ noreturn ]] BOOST_FORCEINLINE
    void throw_stored_error()
    {
        if constexpr ( std::is_trivially_copyable_v<Error> && sizeof( result_or_error ) <= 2 * sizeof( void * ) )
            throw_copy( error_ );
        else
            throw_error();
    }

protected:
    result_or_error( result_or_error && __restrict other ) noexcept( std::is_nothrow_move_constructible_v<Error> )
        : succeeded_( other.succeeded_ ), inspected_( false )
    {
        // A result_or_error made from a returned fallible_result leaves that temporary inspected, so it does not throw.
        other.inspected_ = true;
        if ( !succeeded_ ) [[ unlikely ]]
        {
            auto const ptr( new ( &error_ ) Error ( std::move( other.error_ ) ) );
            BOOST_ASSUME( ptr );
            BOOST_ASSUME( !other.succeeded_ );
        }
        BOOST_ASSUME( other.inspected_ );
    }

private: friend class fallible_result<void, Error>;
#ifdef BOOST_MSVC
    #pragma warning( push )
    #pragma warning( disable : 4510 ) // Default constructor was implicitly defined as deleted.
    #pragma warning( disable : 4624 ) // Destructor was implicitly defined as deleted because a base class destructor is inaccessible or deleted.
#endif // BOOST_MSVC
    union { Error error_; };
#ifdef BOOST_MSVC
    #pragma warning( pop )
#endif // BOOST_MSVC

protected:
            bool const succeeded_;
    mutable bool       inspected_;
}; // class result_or_error 'void result' specialisation


template <typename Result, typename Error> bool operator==( result_or_error<Result, Error> const & result, no_err_t ) noexcept { return  result.succeeded(); }
template <typename Result, typename Error> bool operator==( result_or_error<Result, Error> const & result, an_err_t ) noexcept { return !result.succeeded(); }
template <typename Result, typename Error> bool operator!=( result_or_error<Result, Error> const & result, no_err_t ) noexcept { return !result.succeeded(); }
template <typename Result, typename Error> bool operator!=( result_or_error<Result, Error> const & result, an_err_t ) noexcept { return  result.succeeded(); }

// Return the error of a failed call from the calling function, whose return type must be constructible from (a copy of)
// that error. The expression is a call returning a fallible_result or a result_or_error; the second macro saves it as a
// result_or_error with the given name.
#define PSI_ERR_PROPAGATE_FAILURE( expression ) \
    { PSI_ERR_SAVE_RESULT_OR_PROPAGATE_FAILURE( psi_err_propagated_result, expression ) }

#define PSI_ERR_SAVE_RESULT_OR_PROPAGATE_FAILURE( result, expression ) \
    ::psi::err::result_or_error result = expression; if ( !result ) return result.error();

//------------------------------------------------------------------------------
} // namespace psi::err
//------------------------------------------------------------------------------
