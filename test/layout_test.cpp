// The payload (the result or the error) sits at the start of a result_or_error, followed by the
// two state flags, and the object is no larger than the payload plus the flags.
#include <psi/err/result_or_error.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <string>

namespace
{
    struct Failure { long long code; char const * what; };
    struct Pair    { long long a, b; };
    struct error_type { int code; };
    struct empty_error {};
    struct flag // 'compressed' result_or_error: bool-convertible Result and an empty Error
    {
        flag() = default;
        constexpr flag( bool const v ) : value{ v } {}
        constexpr operator bool() const { return value; }
        bool value{ false };
    };
    struct Address { std::string host; unsigned short port; };

    using namespace psi::err;

    // The smallest object holding the larger payload and the two flags.
    template <typename Result, typename Error>
    std::size_t constexpr smallest{ ( std::max( sizeof( Result ), sizeof( Error ) ) + 2 + std::max( alignof( Result ), alignof( Error ) ) - 1 )
                                    / std::max( alignof( Result ), alignof( Error ) ) * std::max( alignof( Result ), alignof( Error ) ) };

    static_assert( sizeof( result_or_error<int      , Failure    > ) == smallest<int      , Failure    > );
    static_assert( sizeof( result_or_error<int      , empty_error> ) == smallest<int      , empty_error> );
    static_assert( sizeof( result_or_error<int      , error_type > ) == smallest<int      , error_type > );
    static_assert( sizeof( result_or_error<Pair     , Failure    > ) == smallest<Pair     , Failure    > );
    static_assert( sizeof( result_or_error<char     , empty_error> ) == smallest<char     , empty_error> );
    static_assert( sizeof( result_or_error<Address  , Failure    > ) == smallest<Address  , Failure    > );
    static_assert( sizeof( result_or_error<std::string, Failure  > ) == smallest<std::string, Failure  > );

    static_assert( alignof( result_or_error<int , Failure    > ) == alignof( Failure ) );
    static_assert( alignof( result_or_error<int , empty_error> ) == alignof( int     ) );

    int failures{ 0 };
    void check( bool const ok, char const * const what ) { if ( !ok ) { ++failures; std::fprintf( stderr, "FAILED: %s\n", what ); } }

    template <typename T, typename U>
    bool at_start( T const & object, U const & member ) noexcept
    {
        return static_cast<void const *>( std::addressof( object ) ) == static_cast<void const *>( std::addressof( member ) );
    }
} // anonymous namespace

int main()
{
    { result_or_error<int , Failure    > const r{ 42                    }; check(  r.succeeded() && at_start( r, *r        ), "result at the start"            ); }
    { result_or_error<int , Failure    > const r{ Failure{ 7, "seven" } }; check( !r.succeeded() && at_start( r, r.error() ), "error at the start"             ); }
    { result_or_error<Pair, error_type > const r{ Pair{ 1, 2 }          }; check(  r.succeeded() && at_start( r, *r        ), "wide result at the start"       ); }
    { result_or_error<flag, empty_error> const r{ flag{ true }          }; check(  r.succeeded() && at_start( r, *r        ), "compressed result at the start" ); }
    { result_or_error<void, Failure    > const r{ Failure{ 7, "seven" } }; check( !r.succeeded() && at_start( r, r.error() ), "void: error at the start"       ); }

    return failures;
}
