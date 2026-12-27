// A fallible_result returned by value is a result_or_error: a result_or_error reference binds to
// the returned object itself (nothing is moved and the object lives as long as the reference), and
// a result_or_error object is made by moving the result or the error out of it. Neither may dangle
// nor require a public move constructor.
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
    struct tracked // counts its moves
    {
        tracked() = default;
        tracked( tracked && ) noexcept { ++moves; }
        static inline int moves{ 0 };
    };

    using namespace psi::err;

    fallible_result<int , error_type > good  () { return 42; }
    fallible_result<int , error_type > bad   () { return error_type{ 7 }; }
    fallible_result<void, error_type > good_v() { return no_err; }
    fallible_result<void, error_type > bad_v () { return error_type{ 7 }; }
    fallible_result<flag, empty_error> good_f() { return flag{ true }; }
    fallible_result<flag, empty_error> bad_f () { return flag{ false }; }
    fallible_result<pair, error_type > good_p() { return pair{ 1, 2 }; }
    fallible_result<tracked, error_type> good_t() { return tracked{}; }

    // Handing a result on: as the other type in a return statement, and unchanged.
    result_or_error<void, error_type> saved    (                                     ) { return bad_v();                }
    fallible_result<void, error_type> rethrown ( result_or_error<void, error_type> r ) { return r.as_fallible_result(); }
    fallible_result<int , error_type> relayed  (                                     ) { return good().propagate();     }
    result_or_error<int , error_type> relayed_r(                                     ) { return good()().propagate();   }

    // The macros end the function with the error of a failed call, and continue it after a succeeded one.
    int after_call{ 0 };
    fallible_result<void, error_type> propagating    ( bool const fail ) { PSI_ERR_PROPAGATE_FAILURE( fail ? bad  ()   : good  ()   ) ++after_call; return no_err; }
    result_or_error<int , error_type> propagating_v  ( bool const fail ) { PSI_ERR_PROPAGATE_FAILURE( fail ? bad_v()   : good_v()   ) ++after_call; return 1;      }
    result_or_error<int , error_type> propagating_roe( bool const fail ) { PSI_ERR_PROPAGATE_FAILURE( fail ? bad  ()() : good  ()() ) ++after_call; return 2;      }
    fallible_result<long, error_type> saving         ( bool const fail ) { PSI_ERR_SAVE_RESULT_OR_PROPAGATE_FAILURE( value, fail ? bad() : good() ) ++after_call; return *value + 1L; }
    fallible_result<void, empty_error> propagating_f ( bool const fail ) { PSI_ERR_PROPAGATE_FAILURE( fail ? bad_f()   : good_f()   ) ++after_call; return no_err; }

    int failures{ 0 };
    void check( bool const ok, char const * const what ) { if ( !ok ) { ++failures; std::fprintf( stderr, "FAILED: %s\n", what ); } }

    // Passing a fallible_result as a result_or_error function argument.
    int by_value    ( result_or_error<int, error_type>    r ) { return r.succeeded() ? *r : -r.error().code; }
    int by_reference( result_or_error<int, error_type> && r ) { return r.succeeded() ? *r : -r.error().code; }
    int by_value_v    ( result_or_error<void, error_type>    r ) { return r.succeeded() ? 1 : -r.error().code; }
    int by_reference_v( result_or_error<void, error_type> && r ) { return r.succeeded() ? 1 : -r.error().code; }
    int by_value_f    ( result_or_error<flag, empty_error>    r ) { return r.succeeded() ? ( ( *r ).value ? 1 : 2 ) : -1; }
    int by_reference_f( result_or_error<flag, empty_error> && r ) { return r.succeeded() ? ( ( *r ).value ? 1 : 2 ) : -1; }
} // anonymous namespace

int main()
{
    { result_or_error<void, error_type > a = propagating    ( true  ); check( !a && a.error().code == 7 , "propagated"                       ); }
    { result_or_error<int , error_type > a = propagating_v  ( true  ); check( !a && a.error().code == 7 , "propagated from void"             ); }
    { result_or_error<int , error_type > a = propagating_roe( true  ); check( !a && a.error().code == 7 , "propagated from a result_or_error"); }
    { result_or_error<long, error_type > a = saving         ( true  ); check( !a && a.error().code == 7 , "propagated instead of saved"      ); }
    { result_or_error<void, empty_error> a = propagating_f  ( true  ); check( !a                        , "propagated, compressed"           ); }
    check( after_call == 0, "nothing runs after a failure" );
    { result_or_error<void, error_type > a = propagating    ( false ); check(  a.succeeded()            , "not propagated"                       ); }
    { result_or_error<int , error_type > a = propagating_v  ( false ); check(  a && *a == 1             , "not propagated from void"             ); }
    { result_or_error<int , error_type > a = propagating_roe( false ); check(  a && *a == 2             , "not propagated from a result_or_error"); }
    { result_or_error<long, error_type > a = saving         ( false ); check(  a && *a == 43            , "saved"                                ); }
    { result_or_error<void, empty_error> a = propagating_f  ( false ); check(  a.succeeded()            , "not propagated, compressed"           ); }
    check( after_call == 5, "everything runs after a success" );

    { result_or_error<int, error_type>    a = good(); check(  a.succeeded() && *a == 42            , "copy-init, value"         ); }
    { result_or_error<int, error_type>    a = bad (); check( !a.succeeded() && a.error().code == 7 , "copy-init, error"         ); }
    { result_or_error<int, error_type> && a = good(); check(  a.succeeded() && *a == 42            , "reference binding, value" ); }
    { result_or_error<int, error_type> && a = bad (); check( !a.succeeded() && a.error().code == 7 , "reference binding, error" ); }

    check( by_value    ( good() ) == 42, "argument, value"           );
    check( by_value    ( bad () ) == -7, "argument, error"           );
    check( by_reference( good() ) == 42, "reference argument, value" );
    check( by_reference( bad () ) == -7, "reference argument, error" );
    check( by_value_v    ( good_v() ) ==  1, "void argument, value"           );
    check( by_value_v    ( bad_v () ) == -7, "void argument, error"           );
    check( by_reference_v( good_v() ) ==  1, "void reference argument, value" );
    check( by_reference_v( bad_v () ) == -7, "void reference argument, error" );
    check( by_value_f    ( good_f() ) ==  1, "compressed argument, value"           );
    check( by_value_f    ( bad_f () ) == -1, "compressed argument, error"           );
    check( by_reference_f( good_f() ) ==  1, "compressed reference argument, value" );
    check( by_reference_f( bad_f () ) == -1, "compressed reference argument, error" );

    // A reference binds to the returned object: the value is not moved again. An object is a
    // separate one: the value is moved into it.
    { tracked::moves = 0; result_or_error<tracked, error_type> && a = good_t(); check( a.succeeded() && tracked::moves == 1, "reference binding does not move" ); }
    { tracked::moves = 0; result_or_error<tracked, error_type>    a = good_t(); check( a.succeeded() && tracked::moves == 2, "copy-init moves once"             ); }
    { tracked::moves = 0; auto a{ good_t().as_result_or_error() };              check( a.succeeded() && tracked::moves == 2, "as_result_or_error moves once"    ); }

    // A failure bound to a reference and then never inspected is thrown when the reference goes
    // out of scope; an inspected one is not.
    {
        bool thrown{ false };
        try { result_or_error<int, error_type> && a = bad(); (void) a; } catch ( error_type const & error ) { thrown = ( error.code == 7 ); }
        check( thrown, "a bound failure that is not inspected throws" );
    }
    {
        bool thrown{ false };
        try { result_or_error<void, error_type> && a = bad_v(); (void) a; } catch ( error_type const & error ) { thrown = ( error.code == 7 ); }
        check( thrown, "a bound void failure that is not inspected throws" );
    }
    {
        bool thrown{ false };
        try { result_or_error<int, error_type> && a = bad(); (void) a.succeeded(); } catch ( ... ) { thrown = true; }
        check( !thrown, "a bound failure that is inspected does not throw" );
    }

    { result_or_error<void, error_type>    a = good_v(); check(  a.succeeded()                        , "void copy-init, value"         ); }
    { result_or_error<void, error_type>    a = bad_v (); check( !a.succeeded() && a.error().code == 7 , "void copy-init, error"         ); }
    { result_or_error<void, error_type> && a = bad_v (); check( !a.succeeded()                        , "void reference binding, error" ); }

    { result_or_error<flag, empty_error> a = good_f(); check(  a.succeeded() && (*a).value , "compressed copy-init, value" ); }
    { result_or_error<flag, empty_error> a = bad_f (); check( !a.succeeded()               , "compressed copy-init, error" ); }

    { auto a{ saved() };               check( !a.succeeded() && a.error().code == 7, "returned as a result_or_error"       ); }
    { auto a{ rethrown( saved() )() }; check( !a.succeeded() && a.error().code == 7, "and back as a fallible_result"       ); }
    { int const a = relayed();         check( a == 42                              , "propagated fallible_result"          ); }
    { auto a{ relayed_r() };           check( a.succeeded() && *a == 42            , "propagated result_or_error"          ); }

    // The members of the value are reachable through ->.
    check( good_p()->second == 2, "member access" );

    // A failure that is not retrieved still throws.
    bool thrown{ false };
    try { (void) static_cast<int>( *bad() ); } catch ( ... ) { thrown = true; }
    check( thrown, "unchecked failure throws" );

    return failures;
}
