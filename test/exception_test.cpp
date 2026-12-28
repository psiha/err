// An unchecked failed result throws a std::system_error that carries the real error code.
#include <psi/err/err.hpp>
#ifdef _WIN32
#   include <psi/err/win32.hpp>
#else
#   include <psi/err/errno.hpp>
#endif

#include <cerrno>
#include <cstdio>
#include <string>
#include <system_error>

namespace
{
#ifdef _WIN32
    using error_type = psi::err::last_win32_error;
    constexpr int           code     { 2 }; // ERROR_FILE_NOT_FOUND
    std::error_category const & category() { return std::system_category(); }
    void raise() { ::SetLastError( code ); }
#else
    using error_type = psi::err::last_errno;
    constexpr int           code     { ENOENT };
    std::error_category const & category() { return std::generic_category(); }
    void raise() { errno = code; }
#endif

    psi::err::fallible_result<std::string, error_type> fails()
    {
        raise();
        return error_type{};
    }
} // anonymous namespace

int main()
{
    try
    {
        (void) fails().throw_if_error( "opening the log" );
        std::fprintf( stderr, "nothing was thrown with a context\n" );
        return 1;
    }
    catch ( std::system_error const & e )
    {
        if ( e.code().value() != code || e.code().category() != category() || !std::string( e.what() ).starts_with( "opening the log" ) )
        {
            std::fprintf( stderr, "wrong error with a context: %d %s\n", e.code().value(), e.what() );
            return 1;
        }
    }

    try
    {
        (void) *fails(); // reading the value of a failed result throws
    }
    catch ( std::system_error const & e )
    {
        bool const ok{ e.code().value() == code && e.code().category() == category() && *e.what() };
        if ( !ok )
            std::fprintf( stderr, "wrong error: %d %s\n", e.code().value(), e.what() );
        return ok ? 0 : 1;
    }
    catch ( ... )
    {
        std::fprintf( stderr, "not a std::system_error\n" );
        return 1;
    }
    std::fprintf( stderr, "nothing was thrown\n" );
    return 1;
}
