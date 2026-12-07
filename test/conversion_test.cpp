// A fallible_result returned by value converts to a result_or_error: by reference binding and by
// copy-initialisation. The conversion must neither dangle nor require a public move constructor.
#include <psi/err/fallible_result.hpp>

#include <cstdio>

namespace
{
    struct error_type { int code; };
    struct empty_error {};
    struct flag // 'compressed' result_or_error: bool-convertible Result and an empty Error
    {
        flag() = default;
        constexpr flag( bool const v ) : value{ v } {}
        constexpr operator bool() const { return value; }
        bool value{ false };
    };

    struct pair { int first, second; };

    using namespace psi::err;

    fallible_result<int , error_type > good  () { return 42; }
    fallible_result<int , error_type > bad   () { return error_type{ 7 }; }
    fallible_result<void, error_type > good_v() { return no_err; }
    fallible_result<void, error_type > bad_v () { return error_type{ 7 }; }
    fallible_result<flag, empty_error> good_f() { return flag{ true }; }
    fallible_result<flag, empty_error> bad_f () { return flag{ false }; }
    fallible_result<pair, error_type > good_p() { return pair{ 1, 2 }; }

    int failures{ 0 };
    void check( bool const ok, char const * const what ) { if ( !ok ) { ++failures; std::fprintf( stderr, "FAILED: %s\n", what ); } }

    // Passing a fallible_result as a result_or_error function argument.
    int by_value( result_or_error<int, error_type> r ) { return r.succeeded() ? *r : -r.error().code; }
} // anonymous namespace

int main()
{
    { result_or_error<int, error_type>    a = good(); check(  a.succeeded() && *a == 42            , "copy-init, value"         ); }
    { result_or_error<int, error_type>    a = bad (); check( !a.succeeded() && a.error().code == 7 , "copy-init, error"         ); }
    { result_or_error<int, error_type> && a = good(); check(  a.succeeded() && *a == 42            , "reference binding, value" ); }
    { result_or_error<int, error_type> && a = bad (); check( !a.succeeded() && a.error().code == 7 , "reference binding, error" ); }

    check( by_value( good() ) == 42, "argument, value" );
    check( by_value( bad () ) == -7, "argument, error" );

    { result_or_error<void, error_type>    a = good_v(); check(  a.succeeded()                        , "void copy-init, value"         ); }
    { result_or_error<void, error_type>    a = bad_v (); check( !a.succeeded() && a.error().code == 7 , "void copy-init, error"         ); }
    { result_or_error<void, error_type> && a = bad_v (); check( !a.succeeded()                        , "void reference binding, error" ); }

    { result_or_error<flag, empty_error> a = good_f(); check(  a.succeeded() && (*a).value , "compressed copy-init, value" ); }
    { result_or_error<flag, empty_error> a = bad_f (); check( !a.succeeded()               , "compressed copy-init, error" ); }

    // The members of the value are reachable through ->.
    check( good_p()->second == 2, "member access" );

    // A failure that is not retrieved still throws.
    bool thrown{ false };
    try { (void) static_cast<int>( *bad() ); } catch ( ... ) { thrown = true; }
    check( thrown, "unchecked failure throws" );

    return failures;
}
