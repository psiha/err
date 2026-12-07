// Uses of a fallible_result and of a result_or_error that must not compile. A fallible_result is
// a single-use rvalue: it is not copied or moved, as an lvalue it gives neither its value nor its
// state, and the part of the result_or_error interface that needs a prior inspection is reachable
// only through a result_or_error. Each case is checked with a concept, so that the test itself
// compiles; the last block makes sure the concepts do detect the corresponding valid uses.
#include <psi/err/fallible_result.hpp>

#include <type_traits>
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

    template <typename T> concept gives_error      = requires( T && t ) { std::forward<T>( t ).error             (); };
    template <typename T> concept gives_inspected  = requires( T && t ) { std::forward<T>( t ).inspected         (); };
    template <typename T> concept gives_succeeded  = requires( T && t ) { std::forward<T>( t ).succeeded         (); };
    template <typename T> concept dereferences     = requires( T && t ) { *std::forward<T>( t )                    ; };
    template <typename T> concept assumes_success  = requires( T && t ) { std::forward<T>( t ).assume_succeeded  (); };
    template <typename T> concept throws_on_demand = requires( T && t ) { std::forward<T>( t ).throw_if_error    (); };
    template <typename T> concept saves_itself     = requires( T && t ) { std::forward<T>( t ).as_result_or_error(); };

    template <typename Result, typename Error>
    constexpr bool rejected
    {
        // not copied, not moved, not created on the heap
        !std::is_copy_constructible_v<fallible_result<Result, Error>> &&
        !std::is_move_constructible_v<fallible_result<Result, Error>> &&
        !std::is_copy_constructible_v<result_or_error<Result, Error>> &&
        !std::is_move_constructible_v<result_or_error<Result, Error>> &&
        // an lvalue fallible_result is not a value, not a condition and not a source of a result_or_error object
        !std::is_convertible_v  <fallible_result<Result, Error> &, bool                          > &&
        !std::is_constructible_v<bool                          , fallible_result<Result, Error> &> &&
        !std::is_constructible_v<result_or_error<Result, Error>, fallible_result<Result, Error> &> &&
        !std::is_constructible_v<result_or_error<Result, Error>, fallible_result<Result, Error> const &> &&
        !gives_succeeded<fallible_result<Result, Error> &> &&
        // the interface of the inspected result is not reachable through the fallible_result
        !gives_error     <fallible_result<Result, Error>   > &&
        !gives_error     <fallible_result<Result, Error> & > &&
        !gives_inspected <fallible_result<Result, Error>   > &&
        !assumes_success <fallible_result<Result, Error>   > &&
        !throws_on_demand<fallible_result<Result, Error>   > &&
        !throws_on_demand<fallible_result<Result, Error> & >
    };

    static_assert( rejected<int , error_type > );
    static_assert( rejected<flag, empty_error> );
    static_assert( rejected<void, error_type > );

    // An lvalue fallible_result is not passed as a result_or_error argument, by value or by reference.
    template <typename Result, typename Error>
    constexpr bool lvalue_not_an_argument
    {
        !std::is_convertible_v<fallible_result<Result, Error> &      , result_or_error<Result, Error>    > &&
        !std::is_convertible_v<fallible_result<Result, Error> const &, result_or_error<Result, Error>    > &&
        !std::is_convertible_v<fallible_result<Result, Error> &      , result_or_error<Result, Error> && >
    };
    static_assert( lvalue_not_an_argument<int , error_type > );
    static_assert( lvalue_not_an_argument<void, error_type > );
    static_assert( lvalue_not_an_argument<flag, empty_error> );

    static_assert( !std::is_convertible_v<fallible_result<int , error_type > &, int > );
    static_assert( !std::is_convertible_v<fallible_result<flag, empty_error> &, flag> );
    static_assert( !dereferences<fallible_result<int , error_type > &> );
    static_assert( !dereferences<fallible_result<flag, empty_error> &> );
    static_assert( !saves_itself<fallible_result<int , error_type > &> );

    // The valid counterparts.
    static_assert( gives_error     <result_or_error<int, error_type> &> );
    static_assert( gives_inspected <result_or_error<int, error_type> &> );
    static_assert( gives_succeeded <result_or_error<int, error_type> &> );
    static_assert( gives_succeeded <fallible_result<int, error_type>  > );
    static_assert( dereferences    <fallible_result<int, error_type>  > );
    static_assert( dereferences    <result_or_error<int, error_type> &> );
    static_assert( assumes_success <result_or_error<int, error_type>  > );
    static_assert( throws_on_demand<result_or_error<int, error_type> &> );
    static_assert( saves_itself    <fallible_result<int, error_type>  > );
    static_assert( std::is_convertible_v  <fallible_result<int, error_type>, int > );
    static_assert( std::is_constructible_v<bool, fallible_result<int, error_type>> );
    static_assert( std::is_constructible_v<result_or_error<int , error_type >, fallible_result<int , error_type >> );
    static_assert( std::is_constructible_v<result_or_error<flag, empty_error>, fallible_result<flag, empty_error>> );
    static_assert( std::is_constructible_v<result_or_error<void, error_type >, fallible_result<void, error_type >> );
    static_assert( std::is_convertible_v<fallible_result<int , error_type > &&, result_or_error<int , error_type > &&> );
    static_assert( std::is_convertible_v<fallible_result<void, error_type > &&, result_or_error<void, error_type > &&> );

    // The layout is that of the result_or_error (a Debug build of the void form adds a flag).
    static_assert( sizeof( fallible_result<int , error_type > ) == sizeof( result_or_error<int , error_type > ) );
    static_assert( sizeof( fallible_result<flag, empty_error> ) == sizeof( result_or_error<flag, empty_error> ) );
#ifdef NDEBUG
    static_assert( sizeof( fallible_result<void, error_type > ) == sizeof( result_or_error<void, error_type > ) );
#endif
} // anonymous namespace

int main() { return 0; }
