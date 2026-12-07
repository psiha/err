// A failed fallible_result that nobody examined is destroyed while another exception is in flight.
//  - With an empty Error and a bool-convertible Result (the 'compressed' form) its error is dropped
//    and the other exception continues.
//  - Otherwise the destructor throws the error during the unwinding and the program terminates (a
//    Debug build may stop at an assertion first).
// Run without arguments for the first case; with "result" or "void" for the cases that terminate.
#define BOOST_ENABLE_ASSERT_HANDLER
#include <psi/err/fallible_result.hpp>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>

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
    struct other_exception {};

    using namespace psi::err;

    fallible_result<int , error_type > bad_result   () { return error_type{ 7 }; }
    fallible_result<void, error_type > bad_void     () { return error_type{ 7 }; }
    fallible_result<flag, empty_error> bad_condition() { return flag{ false };   }

    bool termination_expected{ false };

    [[ noreturn ]] void stopped( char const * const how )
    {
        if ( !termination_expected )
            std::fprintf( stderr, "FAILED: unexpected %s\n", how );
        std::_Exit( termination_expected ? 0 : 1 );
    }
} // anonymous namespace

namespace boost
{
    void assertion_failed    ( char const *,               char const *, char const *, long ) { stopped( "assertion failure" ); }
    void assertion_failed_msg( char const *, char const *, char const *, char const *, long ) { stopped( "assertion failure" ); }
} // namespace boost

int main( int const argc, char const * const argv[] )
{
    std::set_terminate( []{ stopped( "termination" ); } );

    if ( argc < 2 )
    {
        try
        {
            bad_condition(), throw other_exception{};
        }
        catch ( other_exception const & ) { return 0; }
        catch ( ...                     ) {}
        std::fprintf( stderr, "FAILED: the other exception did not arrive\n" );
        return 1;
    }

    termination_expected = true;
    try
    {
        if ( !std::strcmp( argv[ 1 ], "void" ) ) bad_void  (), throw other_exception{};
        else                                     bad_result(), throw other_exception{};
    }
    catch ( ... ) {}
    std::fprintf( stderr, "FAILED: the program did not terminate\n" );
    return 1;
}
