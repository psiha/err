// succeeded() marks the result as inspected even when the call is not inlined and its return value
// is not used (a function declared pure may be dropped together with its store).
#include <psi/err/result_or_error.hpp>

#include <cstdio>
#include <utility>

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

    using namespace psi::err;

    int failures{ 0 };
    void check( bool const ok, char const * const what ) { if ( !ok ) { ++failures; std::fprintf( stderr, "FAILED: %s\n", what ); } }
} // anonymous namespace

int main()
{
    { result_or_error<int , error_type > a{ error_type{ 7 } }; (void) a.succeeded(); check( a.inspected(), "result and error"        ); }
    { result_or_error<int , error_type > a{ 42              }; (void) a.succeeded(); check( a.inspected(), "result and error, value" ); }
    { result_or_error<flag, empty_error> a{ flag{ false }   }; (void) a.succeeded(); check( a.inspected(), "compressed"              ); }
    { result_or_error<void, error_type > a{ error_type{ 7 } }; (void) a.succeeded(); check( a.inspected(), "void"                    ); }
    { result_or_error<void, error_type > a{ no_err          }; (void) a.succeeded(); check( a.inspected(), "void, value"             ); }

    // assume_succeeded() also counts as an inspection.
    { result_or_error<int , error_type > a{ 42           }; (void) std::move( a ).assume_succeeded(); check( a.inspected(), "assume_succeeded"            ); }
    { result_or_error<flag, empty_error> a{ flag{ true } }; (void) std::move( a ).assume_succeeded(); check( a.inspected(), "compressed assume_succeeded" ); }
    { result_or_error<void, error_type > a{ no_err       };        std::move( a ).assume_succeeded(); check( a.inspected(), "void assume_succeeded"       ); }

    return failures;
}
