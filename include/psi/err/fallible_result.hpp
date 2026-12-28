////////////////////////////////////////////////////////////////////////////////
///
/// \file fallible_result.hpp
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

#include "result_or_error.hpp"

#include <boost/assert.hpp>
#include <boost/config.hpp>

// The Debug-only misuse check (live and inspected fallible_results per thread) keeps its state in
// a header-defined thread-local variable. That ties every module that uses fallible_result to its
// process: a macOS dylib containing a thread-local variable is never unloaded, and with GCC on
// Linux the variable's unique symbol keeps the shared library mapped. So the check is opt-in:
// define PSI_ERR_FALLIBLE_RESULT_SANITIZER to 1 in a Debug build of an executable that wants it.
#ifndef PSI_ERR_FALLIBLE_RESULT_SANITIZER
#   define PSI_ERR_FALLIBLE_RESULT_SANITIZER 0
#endif
#if PSI_ERR_FALLIBLE_RESULT_SANITIZER && defined( NDEBUG )
#   error "PSI_ERR_FALLIBLE_RESULT_SANITIZER needs a Debug build (it is the Debug-only misuse check)."
#endif

#ifndef NDEBUG
#include <exception>
#ifdef __APPLE__
#include <Availability.h>
#include <TargetConditionals.h>
#endif
#endif // !NDEBUG

#include <cstdint>
#include <new>
#include <type_traits>
#include <utility>
//------------------------------------------------------------------------------
namespace psi::err
{
//------------------------------------------------------------------------------

////////////////////////////////////////////////////////////////////////////////
///
/// \class fallible_result
///
/// \brief A result_or_error that throws its error if nobody inspected it. It
/// can either:
/// - be inspected as a result_or_error (error handling mode): in place, by
///   binding a result_or_error reference to it, or moved into a
///   result_or_error object
/// - try-convert to Result for a successful call or throw the Error object
///   otherwise (exception handling mode).
///
/// \detail
/// These objects are designed to be used solely as rvalues, i.e. they are not
/// meant to be saved (on the stack or as members): either they are to be left
/// unreferenced or implicitly converted to T [when they self(convert&)throw in
/// case of failure] or to be explicitly saved for later inspection (converted
/// to a result_or_error lvalue).<BR>
/// Correct usage is enforced at compile-time where possible and with runtime
/// assertions in the very few areas where the language does not yet provide the
/// necessary constructs (e.g. rvalue destructors) for compile-time checks.<BR>
/// One such area is especially tricky: the handling of multiple 'live'
/// (coexisting) fallible_results per-thread. Normally this would indicate a
/// programmer error (i.e. that the programmer accidentally saved a
/// fallible_result, e.g. in an auto variable, and forgot about it so
/// compile-time checks didn't kick in) except in one case: expressions with
/// multiple function calls that return/create fallible_results (e.g. calls to
/// functions with multiple parameters). Because the standard (intentionally)
/// leaves the order of construction of function arguments unspecified (even to
/// the point that the implicit conversion of a return fallible_result<T, err_t>
/// to T or result_or_error<T, err_t> is not guaranteed to happen before the
/// construction of the next fallible_result<U, err_t> begins in the current
/// expression) we have to allow the possibility of multiple coexisting
/// fallible_results[1]. However, two bad things happen if we allow this:
/// * correct usage cannot be checked as 'neatly' - we can only check that at
///   least one fallible_result instance has been inspected on a given thread
///   before leaving the current scope (or an exception has been thrown by '3rd
///   party code')
/// * multiple live fallible_results -> multiple possibly throwing destructors
///   -> possible std::terminate call. Only the 'compressed' form (a bool
///   convertible Result with an empty Error) does not throw while another
///   exception is in flight: it drops its error instead. [2] The other forms
///   throw during the unwinding and the program terminates (see
///   test/unwinding_test.cpp).
/// <BR>
/// [1] One exception, for obvious reasons, are void functions (returning
/// fallible_result<void, err_t>). For this reason the fallible_result<void>
/// partial specialisation does not allow multiple coexisting instances.
/// [2] This does mean that construction of other parameters can proceed even
/// if a previous one has already failed but this is actually not that different
/// from what has to be expected anyway precisely because of the undefined order
/// in which parameters are constructed. If this behaviour is undesired/strictly
/// prohibited it can be solved two ways:
/// * on the 'library' side - Psi.Err/fallible_result can provide a
///   'failed_result_pending()'-like function (the equivalent of
///   std::uncaught_exception()) which a function returning a fallible_result
///   can check and abort/return early if necessary
/// * on the 'client' side - the user can simply first save the fallible_results
///   as named (T or result_or_error<T>) objects/lvalues and then call the
///   function/evaulate the expression with the multiple objects/arguments.
/// (see more @
/// http://boost.2283326.n4.nabble.com/err-RFC-td4681600.html#a4681672)
///
////////////////////////////////////////////////////////////////////////////////

#if PSI_ERR_FALLIBLE_RESULT_SANITIZER
namespace detail
{
    struct fallible_result_sanitizer
    {
        std::uint8_t live_instance_counter  = 0;
        bool         at_least_one_inspected = false;

        std::uint8_t live_void_instance_counter = 0;

        static BOOST_THREAD_LOCAL_POD fallible_result_sanitizer singleton;

        static void    add_instance(                      ) { singleton.   add_instance_aux(           ); }
        static void remove_instance( bool const inspected ) { singleton.remove_instance_aux( inspected ); }

    private:
        void add_instance_aux() { ++live_instance_counter; }

        void remove_instance_aux( bool const inspected )
        {
            BOOST_ASSERT_MSG( live_instance_counter > 0, "Mismatched add/remove instance." );
            at_least_one_inspected |= inspected;
            --live_instance_counter;
            BOOST_ASSERT_MSG
            (
                at_least_one_inspected ||
                live_instance_counter  ||   // there are still live fallible_results (allow that one of those will be inspected even if none have been so far)
                std::uncaught_exceptions(), // a '3rd party' exception caused early exit
                "Uninspected fallible_result<T>."
            );
            at_least_one_inspected &= ( live_instance_counter != 0 );
        }
    }; // struct fallible_result_sanitizer

    inline BOOST_THREAD_LOCAL_POD fallible_result_sanitizer fallible_result_sanitizer::singleton;
} // namespace detail
#endif // PSI_ERR_FALLIBLE_RESULT_SANITIZER

template <class Result, class Error>
class [[ PSI_ERR_TRIVIAL_ABI ]] fallible_result : public result_or_error<Result, Error>
{
private:
    using base = result_or_error<Result, Error>;

public:
    template <typename ... T>
    fallible_result( T && __restrict ... argument ) noexcept( std::is_nothrow_constructible<base, T &&...>::value )
        : base( std::forward<T>( argument )... )
    {
    #if PSI_ERR_FALLIBLE_RESULT_SANITIZER
        detail::fallible_result_sanitizer::add_instance();
    #endif
        BOOST_ASSUME( !this->inspected_ );
    }

    fallible_result( fallible_result const & ) = delete;

    BOOST_ATTRIBUTES( BOOST_MINSIZE ) PSI_RELEASE_FORCEINLINE
    ~fallible_result() noexcept( false )
    {
    #if PSI_ERR_FALLIBLE_RESULT_SANITIZER
        detail::fallible_result_sanitizer::remove_instance( this->inspected_ );
    #endif
        base::throw_if_uninspected_error();
        BOOST_ASSUME( this->inspected_ ); // see throw_if_error()
    }

    // Due to rules regarding NRVO, over which a programmer has no control,
    // move and copy constructors have to be made private to avoid the case of
    // someone saving a fallible_result to a local named variable, inspecting it
    // (using std::move) and then unconditionally returning it to the
    // caller/further up the chain: the compiler is free to return the inspected
    // value directly - which can cause incorrect behaviour in the caller, e.g.
    // an error is not thrown because the returned fallible_result instance has
    // the inspected_ flag set to true. The current workaround, if you require
    // that sort of usage, is to return calling propagate (which inhibts NRVO)
    // (e.g. return my_result.propagate();).
    // https://en.cppreference.com/w/cpp/language/copy_elision
    fallible_result propagate() noexcept( std::is_nothrow_move_constructible_v<Result> ) { return std::move( *this ); }

    // A fallible_result is a result_or_error:
    //  - result_or_error<R, E> && a = f(); binds to the returned object itself, which then lives
    //    as long as the reference: nothing is moved. If a is never inspected its error is still
    //    thrown, when a goes out of scope.
    //  - result_or_error<R, E> a = f(); auto a{ f().as_result_or_error() }; and auto a{ f()() };
    //    move the result or the error into a separate object.
    // The reference pays off when the result or the error is expensive to move. For trivially
    // copyable ones the separate object costs nothing, and unlike the bound fallible_result it has
    // no destructor check left to run at the end of its scope (or when an exception passes).
    base as_result_or_error() && noexcept { BOOST_ASSUME( !this->inspected_ ); return static_cast<fallible_result &&>( *this ); }
    base operator()        () && noexcept { return std::move( *this ).as_result_or_error(); }

    operator Result && () && { return std::move( result() ); }

    Result && operator *  () && { return  result(); }
    Result *  operator -> () && { Result && result{ this->result() }; return std::addressof( result ); }

    explicit operator bool() && noexcept { return base::succeeded(); }

    /// \brief The Result, or an exception that also says what was being done:
    /// make_exception( error, context ), e.g. a std::system_error whose what() begins with context.
    /// Everything but the test is out of line, and nothing is left for the destructor to test.
    PSI_RELEASE_FORCEINLINE
    Result throw_if_error( char const * const context ) &&
    {
        if ( !base::succeeded() ) [[ unlikely ]]
        {
            detail::inspected_on_scope_exit const mark{ this->inspected_ };
            detail::throw_with_context<Error>( base::error(), context );
        }
        return static_cast<Result &&>( this->result_ );
    }

    // Mirrors fallible_result<void, Error>::succeeded() below - required by the free
    // operator==/!= overloads at the bottom of this file, which are written generically over
    // every Result (void included) and therefore need this member on both specialisations.
    bool succeeded() && noexcept { return base::succeeded(); }

    void ignore_failure() BOOST_RESTRICTED_THIS && noexcept { this->inspected_ = true; }

private:
    fallible_result( fallible_result && __restrict other ) noexcept( std::is_nothrow_constructible_v<base, fallible_result &&> )
        : base( static_cast<base &&>( other ) )
    {
#   if PSI_ERR_FALLIBLE_RESULT_SANITIZER
        detail::fallible_result_sanitizer::add_instance();
#   endif
        BOOST_ASSUME( other.inspected_ == true  );
        BOOST_ASSUME( this->inspected_ == false );
    }

    Result && result()
    {
        base::throw_if_error();
        BOOST_ASSUME( this->inspected_ );
      //BOOST_ASSUME( this->succeeded_ ); // the 'compressed' specialisation does not have the 'succeeded_' member
        return static_cast<Result &&>( this->result_ );
    }

private: // The rest of the result_or_error interface is for the result_or_error a fallible_result is inspected as.
    using base::as_fallible_result;
    using base::assume_succeeded;
    using base::error;
    using base::inspected;
    using base::make_exception_ptr;
    using base::throw_error;
    using base::throw_if_error;
    using base::throw_if_uninspected_error;

private: // prevent bogus heap creation
    void * operator new     (         std::size_t                         ) = delete;
    void * operator new[]   (         std::size_t                         ) = delete;
    void * operator new     (         std::size_t, std::nothrow_t const & ) = delete;
    void * operator new[]   (         std::size_t, std::nothrow_t const & ) = delete;
    void   operator delete  ( void *                                      ) = delete;
    void   operator delete[]( void *                                      ) = delete;
    void   operator delete  ( void *, std::size_t                         ) = delete;
    void   operator delete[]( void *, std::size_t                         ) = delete;

}; // class fallible_result


////////////////////////////////////////////////////////////////////////////////
///
/// fallible_result<void, Error> specialisation for void-return functions.
///
////////////////////////////////////////////////////////////////////////////////

template <class Error> using possible      = fallible_result<void, Error>;
template <class Error> using fallible_with = fallible_result<void, Error>;

template <class Error>
class [[ PSI_ERR_TRIVIAL_ABI ]] fallible_result<void, Error> //...mrmlj...kill the duplication...
    : public result_or_error<void, Error>
{
public:
    using result = result_or_error<void, Error>;

public:
    template <typename ... T>
    fallible_result( T && __restrict ... argument ) noexcept( std::is_nothrow_constructible<result, T && ...>::value )
        : result( std::forward<T>( argument )... )
    {
#   if PSI_ERR_FALLIBLE_RESULT_SANITIZER
        BOOST_ASSERT_MSG
        (
            detail::fallible_result_sanitizer::singleton.live_void_instance_counter++ == 0,
            "More than one fallible_result<void> instance detected"
        );
#   endif
        BOOST_ASSUME( !this->inspected_ );
    }

    BOOST_OPTIMIZE_FOR_SIZE_BEGIN() PSI_RELEASE_FORCEINLINE
    ~fallible_result() noexcept( false )
    {
#   if PSI_ERR_FALLIBLE_RESULT_SANITIZER
        BOOST_ASSERT_MSG
        (
            detail::fallible_result_sanitizer::singleton.live_void_instance_counter-- == 1 + moved_from_,
            "More than one fallible_result<void> instance detected"
        );
#   endif
        result::throw_if_uninspected_error();
        BOOST_ASSUME( this->inspected_ );
    }
    BOOST_OPTIMIZE_FOR_SIZE_END()

    // see the note in the main template
    fallible_result propagate() noexcept( std::is_nothrow_move_constructible_v<result> ) { return std::move( *this ); }

    // see the note in the main template
    result operator()() && noexcept { return static_cast<fallible_result &&>( *this ); }

    bool succeeded() && noexcept { return result::succeeded(); }

    explicit operator bool() && noexcept { return std::move( *this ).succeeded(); }

    // see the note in the main template
    PSI_RELEASE_FORCEINLINE
    void throw_if_error( char const * const context ) &&
    {
        if ( !result::succeeded() ) [[ unlikely ]]
        {
            detail::inspected_on_scope_exit const mark{ this->inspected_ };
            detail::throw_with_context<Error>( result::error(), context );
        }
    }

    void ignore_failure() && noexcept { std::move( *this ).succeeded(); }

private: // see not for propagate()
    fallible_result( fallible_result && __restrict other ) noexcept( std::is_nothrow_move_constructible_v<result> )
        : result( static_cast<result &&>( other ) )
    {
#   ifndef NDEBUG
        BOOST_ASSERT( !other.moved_from_ );
        other.moved_from_ = true;
#   if PSI_ERR_FALLIBLE_RESULT_SANITIZER
        BOOST_ASSERT_MSG
        (
            detail::fallible_result_sanitizer::singleton.live_void_instance_counter++ == /*other destructor yet has to be called*/1,
            "More than one fallible_result<void> instance detected"
        );
#   endif
#   endif
        BOOST_ASSUME( !this->inspected_ );
    }

private: // see the note in the main template
    using result::as_fallible_result;
    using result::assume_succeeded;
    using result::error;
    using result::inspected;
    using result::make_exception_ptr;
    using result::throw_error;
    using result::throw_if_error;
    using result::throw_if_uninspected_error;

private: // prevent bogus heap creation
    void * operator new     (         std::size_t                         ) = delete;
    void * operator new[]   (         std::size_t                         ) = delete;
    void * operator new     (         std::size_t, std::nothrow_t const & ) = delete;
    void * operator new[]   (         std::size_t, std::nothrow_t const & ) = delete;
    void   operator delete  ( void *                                      ) = delete;
    void   operator delete[]( void *                                      ) = delete;
    void   operator delete  ( void *, std::size_t                         ) = delete;
    void   operator delete[]( void *, std::size_t                         ) = delete;

#ifndef NDEBUG
private:
    bool moved_from_{ false };
#endif
}; // class fallible_result<void, Error>

// result_or_error saved = f(); for an f() that returns a fallible_result.
template <typename Result, typename Error> result_or_error( fallible_result<Result, Error> && ) -> result_or_error<Result, Error>;


template <typename Result, typename Error> bool operator==( fallible_result<Result, Error> && result, no_err_t ) noexcept { return  std::move( result ).succeeded(); }
template <typename Result, typename Error> bool operator==( fallible_result<Result, Error> && result, an_err_t ) noexcept { return !std::move( result ).succeeded(); }
template <typename Result, typename Error> bool operator!=( fallible_result<Result, Error> && result, no_err_t ) noexcept { return !std::move( result ).succeeded(); }
template <typename Result, typename Error> bool operator!=( fallible_result<Result, Error> && result, an_err_t ) noexcept { return  std::move( result ).succeeded(); }


template <typename T>
using infallible_result = T;

//------------------------------------------------------------------------------
} // namespace psi::err
//------------------------------------------------------------------------------
