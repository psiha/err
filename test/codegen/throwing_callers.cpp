// Callers that leave a failure to be thrown. The codegen test compiles this file to optimised
// LLVM IR and checks that none of these callers needs an unwind cleanup (a landing pad).
#include <psi/err/fallible_result.hpp>

namespace codegen_probe
{
    struct error_type { int code; };
    struct wide_error { long long code; char const * what; };
    struct wide       { long long a, b, c, d; }; // returned in memory
    struct empty_error {};
    int make_exception( error_type , char const * context ) noexcept;
    int make_exception( wide_error , char const * context ) noexcept;
    int make_exception( empty_error, char const * context ) noexcept;
    struct flag // 'compressed' result_or_error: bool-convertible Result and an empty Error
    {
        flag() = default;
        constexpr flag( bool const v ) : value{ v } {}
        constexpr operator bool() const { return value; }
        bool value{ false };
    };

    using namespace psi::err;

    fallible_result<int , error_type > small    () noexcept;
    fallible_result<wide, wide_error > large    () noexcept;
    fallible_result<flag, empty_error> condition() noexcept;
    fallible_result<void, wide_error > nothing  () noexcept;

    int       convert_small    () { int  const x = small    (); return x;         }
    long long convert_large    () { wide const x = large    (); return x.a + x.d; }
    bool      convert_condition() { flag const x = condition(); return x.value;   }
    int       dereference_small() { return *small();                               }
    long long member_of_large  () { return large()->d;                             }
    int       discard_small    () { small  (); return 1;                           }
    int       discard_large    () { large  (); return 1;                           }
    int       discard_nothing  () { nothing(); return 1;                           }
    int       context_small    () { return small().throw_if_error( "small" );          }
    long long context_large    () { return large().throw_if_error( "large" ).d;        }
    bool      context_condition() { return condition().throw_if_error( "condition" );  }
    int       context_nothing  () { nothing().throw_if_error( "nothing" ); return 1;   }
} // namespace codegen_probe
