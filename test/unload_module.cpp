// A shared library that uses fallible_result, for unload_test.cpp.
#include <psi/err/err.hpp>
#include <psi/err/errno.hpp>

#include <cerrno>
#include <string>

namespace
{
    psi::err::fallible_result<std::string, psi::err::last_errno> half( int const value )
    {
        if ( value % 2 )
        {
            errno = EINVAL;
            return psi::err::last_errno{};
        }
        return std::string( static_cast<std::size_t>( value / 2 ), 'x' );
    }
} // anonymous namespace

extern "C" __attribute__(( visibility( "default" ) )) int psi_err_unload_module_use()
{
    std::string const result{ half( 8 ) };
    return static_cast<int>( result.size() );
}
