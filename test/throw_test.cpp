// A failed fallible_result throws its error when it is converted to the result and when it is left
// unexamined. The error is thrown once and destroyed once, a succeeded result gives its value and
// an inspected or ignored failure does not throw.
#include <psi/err/fallible_result.hpp>

#include <cstdio>
#include <string>

namespace
{
    struct error_type { int code; };
    struct wide_error { long long code; char const * what; }; // with wide below: a result that is returned in memory
    struct wide       { long long a, b, c, d; };
    struct empty_error {};
    struct with_context { int code; std::string context; };
    with_context make_exception( error_type  const error, char const * const context ) { return { error.code, context }; }
    with_context make_exception( wide_error  const error, char const * const context ) { return { static_cast<int>( error.code ), context }; }
    with_context make_exception( empty_error            , char const * const context ) { return { 7, context }; }
    struct flag // 'compressed' result_or_error: bool-convertible Result and an empty Error
    {
        flag() = default;
        constexpr flag( bool const v ) : value{ v } {}
        constexpr operator bool() const { return value; }
        bool value{ false };
    };
    struct counted_error // counts its live instances
    {
        explicit counted_error( int const c           ) : code{ c          } { ++live; }
        counted_error( counted_error const & other    ) : code{ other.code } { ++live; }
        ~counted_error() { --live; }
        int code;
        static inline int live{ 0 };
    };

    using namespace psi::err;

    bool fail{ false };

    fallible_result<int        , error_type   > small    () { if ( fail ) return error_type{ 7 }            ; return 42;                                         }
    fallible_result<wide       , wide_error   > large    () { if ( fail ) return wide_error{ 7, "seven" }   ; return wide{ 1, 2, 3, 4 };                         }
    fallible_result<flag       , empty_error  > condition() {                                                 return flag{ !fail };                              }
    fallible_result<std::string, counted_error> text     () { if ( fail ) return counted_error{ 7 }         ; return std::string( "a text longer than the small buffer" ); }
    fallible_result<void       , error_type   > nothing  () { if ( fail ) return error_type{ 7 }            ; return no_err;                                     }
    fallible_result<void       , empty_error  > nothing_e() { if ( fail ) return empty_error{}              ; return no_err;                                     }

    // The functions that throw have the default calling convention: with any other, each of
    // their callers has to save the registers which that convention does not preserve. (A pointer
    // to a function with another calling convention does not convert to these pointer types.)
    [[ maybe_unused ]] void ( * const free_thrower )( error_type && ){ &make_and_throw_exception<error_type> };
    [[ maybe_unused ]] void ( result_or_error<void, error_type>::* const member_thrower )(){ &result_or_error<void, error_type>::throw_error };

    int failures{ 0 };
    void check( bool const ok, char const * const what ) { if ( !ok ) { ++failures; std::fprintf( stderr, "FAILED: %s\n", what ); } }

    template <typename Error, typename Action>
    bool throws( Action && action )
    {
        try { action(); } catch ( Error const & ) { return true; } catch ( ... ) {}
        return false;
    }
    template <typename Error, typename Action>
    bool throws( Action && action, int const code )
    {
        try { action(); } catch ( Error const & error ) { return error.code == code; } catch ( ... ) {}
        return false;
    }
} // anonymous namespace

int main()
{
    fail = false;
    { int         const x = small    (); check( x == 42                      , "value"                 ); }
    { wide        const x = large    (); check( x.a == 1 && x.d == 4         , "wide value"            ); }
    { flag        const x = condition(); check( x.value                      , "compressed value"      ); }
    { std::string const x = text     (); check( x.size() == 35               , "text value"            ); }
    check( *small() == 42 && large()->d == 4, "value through * and ->" );
    check( !throws<error_type >( []{ small    (); } ), "a discarded success does not throw"            );
    check( !throws<error_type >( []{ nothing  (); } ), "a discarded void success does not throw"       );
    check( !throws<empty_error>( []{ condition(); } ), "a discarded compressed success does not throw" );

    fail = true;
    check( throws<error_type   >( []{ int         const x = small    (); (void) x; }, 7 ), "conversion throws"                  );
    check( throws<wide_error   >( []{ wide        const x = large    (); (void) x; }, 7 ), "wide conversion throws"             );
    check( throws<empty_error  >( []{ flag        const x = condition(); (void) x; }    ), "compressed conversion throws"       );
    check( throws<counted_error>( []{ std::string const x = text     (); (void) x; }, 7 ), "text conversion throws"             );
    check( throws<error_type   >( []{ (void) *small ();                             }, 7 ), "* throws"                           );
    check( throws<wide_error   >( []{ (void) large()->d;                            }, 7 ), "-> throws"                          );
    check( throws<error_type   >( []{ small    ();                                  }, 7 ), "a discarded failure throws"         );
    check( throws<wide_error   >( []{ large    ();                                  }, 7 ), "a discarded wide failure throws"    );
    check( throws<empty_error  >( []{ condition();                                  }    ), "a discarded compressed failure throws" );
    check( throws<counted_error>( []{ text     ();                                  }, 7 ), "a discarded text failure throws"    );
    check( throws<error_type   >( []{ nothing  ();                                  }, 7 ), "a discarded void failure throws"    );
    check( throws<empty_error  >( []{ nothing_e();                                  }    ), "a discarded void failure with an empty error throws" );
    check( counted_error::live == 0, "every error object was destroyed" );

    check( !throws<error_type   >( []{ small    ().ignore_failure();                    } ), "an ignored failure does not throw"       );
    check( !throws<error_type   >( []{ (void) small  ().succeeded();                    } ), "a tested failure does not throw"         );
    check( !throws<error_type   >( []{ (void) nothing().succeeded();                    } ), "a tested void failure does not throw"    );
    check( !throws<error_type   >( []{ nothing  ().ignore_failure();                    } ), "an ignored void failure does not throw"  );
    check( !throws<empty_error  >( []{ condition().ignore_failure();                    } ), "an ignored compressed failure does not throw" );
    check( !throws<wide_error   >( []{ auto const r{ large().as_result_or_error() }; (void) r.succeeded(); } ), "a saved failure does not throw" );
    check( !throws<counted_error>( []{ auto const r{ text ().as_result_or_error() }; (void) r.succeeded(); } ), "a saved text failure does not throw" );
    check( counted_error::live == 0, "every saved error object was destroyed" );

    // throw_if_error( context ) throws make_exception( error, context ) and gives the value otherwise.
    auto const throws_context
    {
        []( auto && action )
        {
            try { action(); } catch ( with_context const & exception ) { return exception.code == 7 && exception.context == "opening"; } catch ( ... ) {}
            return false;
        }
    };
    check( throws_context( []{ (void) small    ().throw_if_error( "opening" ); } ), "a failure throws with its context"                 );
    check( throws_context( []{ (void) large    ().throw_if_error( "opening" ); } ), "a wide failure throws with its context"            );
    check( throws_context( []{ (void) condition().throw_if_error( "opening" ); } ), "a compressed failure throws with its context"      );
    check( throws_context( []{        nothing  ().throw_if_error( "opening" ); } ), "a void failure throws with its context"            );
    check( throws_context( []{        nothing_e().throw_if_error( "opening" ); } ), "a void failure with an empty error throws with its context" );
    fail = false;
    check( small().throw_if_error( "opening" ) == 42 && large().throw_if_error( "opening" ).d == 4 && condition().throw_if_error( "opening" ).value, "a success gives its value" );
    check( !throws_context( []{ nothing().throw_if_error( "opening" ); } ), "a void success does not throw" );
    fail = true;

    // throw_if_error() counts as an inspection also when it throws.
    {
        result_or_error<int, error_type> r{ error_type{ 7 } };
        check( throws<error_type>( [ & ]{ r.throw_if_error(); }, 7 ) && r.inspected(), "throw_if_error throws and inspects" );
    }
    {
        result_or_error<void, error_type> r{ error_type{ 7 } };
        check( throws<error_type>( [ & ]{ r.throw_if_error(); }, 7 ) && r.inspected(), "void throw_if_error throws and inspects" );
    }
    {
        result_or_error<int, error_type> r{ 42 };
        r.throw_if_uninspected_error();
        check( r.inspected() && *r == 42, "throw_if_uninspected_error inspects a success" );
    }

    return failures;
}
