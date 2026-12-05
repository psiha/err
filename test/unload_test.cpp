// A library that uses fallible_result must be unloadable again: a thread-local variable in the
// header path would keep a macOS dylib mapped after dlclose.
#include <dlfcn.h>

#include <cstdio>

int main( int const argc, char * const argv[] )
{
    if ( argc != 2 )
        return 2;
    void * const module{ ::dlopen( argv[ 1 ], RTLD_NOW ) };
    if ( !module )
    {
        std::fprintf( stderr, "dlopen failed: %s\n", ::dlerror() );
        return 2;
    }
    auto const use{ reinterpret_cast<int (*)()>( ::dlsym( module, "psi_err_unload_module_use" ) ) };
    if ( !use || use() != 4 )
        return 3;
    if ( ::dlclose( module ) != 0 )
        return 4;
    if ( void * const still_loaded{ ::dlopen( argv[ 1 ], RTLD_NOW | RTLD_NOLOAD ) } )
    {
        std::fprintf( stderr, "the library is still loaded after dlclose\n" );
        ::dlclose( still_loaded );
        return 1;
    }
    return 0;
}
