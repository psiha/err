// Callers of functions whose fallible_result is returned in registers. The codegen test compiles
// this file to optimised LLVM IR and checks that none of these callers puts the result in memory
// (an alloca): the error is handed to the function that throws it by value.
#include <psi/err/fallible_result.hpp>

namespace codegen_probe
{
    struct error_type { int code; };
    struct empty_error {};
    struct handle // 'compressed' result_or_error: bool-convertible Result and an empty Error
    {
        constexpr operator bool() const { return value >= 0; }
        long long value{ -1 };
    };

    using namespace psi::err;

    fallible_result<int   , error_type > small    () noexcept;
    fallible_result<handle, empty_error> open     () noexcept;
    fallible_result<void  , error_type > nothing  () noexcept;
    fallible_result<void  , empty_error> nothing_e() noexcept;

    int       convert_small    () { int    const x = small(); return x;       }
    long long convert_handle   () { handle const x = open (); return x.value; }
    int       discard_small    () { small    (); return 1;                    }
    int       discard_nothing  () { nothing  (); return 1;                    }
    int       discard_nothing_e() { nothing_e(); return 1;                    }
} // namespace codegen_probe
