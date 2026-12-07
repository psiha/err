// A value becomes the Result or the Error of a result_or_error / fallible_result by the better
// match; the call is ill-formed only when both match equally well.
#include <psi/err/fallible_result.hpp>

#include <cstdio>
#include <type_traits>

namespace
{
    struct Failure { int code; char const * what; }; // an aggregate: constructible from an int by C++20 parenthesised aggregate initialisation
    enum plain_error { not_found = 2 };              // converts implicitly to int
    struct empty_error {};
    struct flag // 'compressed' result_or_error: bool-convertible Result and an empty Error
    {
        flag() = default;
        constexpr flag( bool const v ) : value{ v } {}
        constexpr operator bool() const { return value; }
        bool value{ false };
    };

    using namespace psi::err;

    static_assert( std::is_constructible_v<Failure, int const &> );

    // No ambiguity: only the Result or only the Error is a match.
    static_assert(  std::is_constructible_v<result_or_error<int, Failure>, int> );
    static_assert(  std::is_constructible_v<result_or_error<int, Failure>, int &> );
    static_assert(  std::is_constructible_v<result_or_error<int, Failure>, int const &> );
    static_assert(  std::is_constructible_v<result_or_error<int, Failure>, Failure const &> );
    // An exact match wins over a conversion.
    static_assert(  std::is_constructible_v<result_or_error<int, plain_error>, plain_error const &> );
    static_assert(  std::is_constructible_v<result_or_error<int, long       >, int const &> );
    static_assert(  std::is_constructible_v<result_or_error<int, long       >, long const &> );
    // Truly ambiguous: a short converts to int and to long equally well.
    static_assert( !std::is_constructible_v<result_or_error<int, long>, short> );

    int failures{ 0 };
    void check( bool const ok, char const * const what ) { if ( !ok ) { ++failures; std::fprintf( stderr, "FAILED: %s\n", what ); } }

    fallible_result<int , Failure    > from_int_lvalue    () { int     const a{ 42 }        ; return a; }
    fallible_result<int , Failure    > from_failure_lvalue() { Failure const e{ 7, "seven" }; return e; }
    fallible_result<flag, empty_error> from_flag_lvalue   () { flag    const f{ true }      ; return f; }
    fallible_result<flag, empty_error> from_bool          () { return false; }
} // anonymous namespace

int main()
{
    { auto const r{ from_int_lvalue    ().as_result_or_error() }; check(  r.succeeded() && *r == 42            , "const int lvalue is the result"         ); }
    { auto const r{ from_failure_lvalue().as_result_or_error() }; check( !r.succeeded() && r.error().code == 7 , "const Failure lvalue is the error"      ); }
    { auto const r{ from_flag_lvalue   ().as_result_or_error() }; check(  r.succeeded() && (*r).value          , "compressed: const lvalue is the result" ); }
    { auto const r{ from_bool          ().as_result_or_error() }; check( !r.succeeded()                        , "compressed: converted from bool"        ); }

    { int         const i{ 3 }        ; result_or_error<int, long       > const r{ i }; check(  r.succeeded()                           , "int const & with an int Result"                        ); }
    { long        const l{ 3 }        ; result_or_error<int, long       > const r{ l }; check( !r.succeeded() && r.error() == 3         , "long const & with a long Error"                        ); }
    { plain_error const e{ not_found }; result_or_error<int, plain_error> const r{ e }; check( !r.succeeded() && r.error() == not_found , "an exact Error match beats a conversion to the Result" ); }

    return failures;
}
