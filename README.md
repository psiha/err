## err - yet another take on C++ error handling.

##### We have throw and std::error_code, what more could one possibly want?

std::error_code&co tried to solve or at least alleviate the problem of overhead of using exceptions (in terms of both source code verbosity and binary code size&speed) with functions which need to report failures that need not be 'exceptional' depending on the context of the call (thereby requiring try-catch blocks that convert exceptions to 'result codes').
Unfortunately, the way it was finally implemented, std::error_code did not quite accomplish what it set out to do:
* in terms of runtime efficiency: 'manual'/explicit EH (try-catch blocks) is no longer needed but the compiler still has to insert hidden EH as it has to treat the functions in question as still possibly throwing (in fact the implementation/codegen of functions which use std::error_code for error reporting becomes even fatter because it has to contain both return-on-error paths and handle exceptions)
* in terms of source code verbosity: again, try-catch blocks are gone but separate error_code objects have to be declared and passed to the desired function.

Enter _psi::err_: 'result objects' (as opposed to just result or error *codes*) which can be examined and branched upon (like with traditional result codes) or left unexamined to self-throw if they contain a failure result (i.e. unlike traditional result codes, they cannot be accidentally ignored). Thanks to latest C++ language features (such as r-value member function overloads) incorrect usage (that could otherwise for example lead to a result object destructor throwing during a stack-unwind) can be disallowed/detected at compile time.


A returned `fallible_result` is a single-use rvalue: it converts to its value (throwing on failure), is saved for later inspection as a `result_or_error` (it is one: `result_or_error<R, E> && a = f();` binds to the returned object itself, so nothing is moved, while `result_or_error<R, E> a = f();` and `auto a{ f().as_result_or_error() };` move the value or the error into a separate object; the reference pays off when those are expensive to move), or can be tested in place with `f().succeeded()` (an rvalue-only `fallible_result` cannot be passed to macros such as gtest's `ASSERT_TRUE` that take an lvalue reference: use `.succeeded()`). `f().throw_if_error( "opening the log" )` gives the value or throws an exception that also says what was being done.

Err specific Boost.Devel discussion(s):
* http://boost.2283326.n4.nabble.com/err-RFC-td4681600.html

Similar libraries and/or discussions where the concept (or a similar one) was first concieved of and/or so far discussed:
* https://github.com/viboes/std-make/blob/master/doc/proposal/expected/DXXXXR0_expected.md
* https://github.com/ned14/boost.outcome
* http://cpptips.com/fallible
* https://github.com/ptal/std-expected-proposal
* https://github.com/ptal/expected
* https://github.com/adityaramesh/ccbase/blob/master/include/ccbase/error/expected.hpp
* https://github.com/robertramey/safe_numerics/blob/master/include/checked_result.hpp
* http://boost.2283326.n4.nabble.com/system-filesystem-v3-Question-about-error-code-arguments-td2630789i40.html
* http://stackoverflow.com/questions/14923346/how-would-you-use-alexandrescus-expectedt-with-void-functions
* https://svn.boost.org/trac/boost/wiki/BestPracticeHandbook#a8.DESIGN:Stronglyconsiderusingconstexprsemanticwrappertransporttypestoreturnstatesfromfunctions
* [About expected\<T, E, Traits=error_traits\<E\>\> @ isocpp](https://groups.google.com/a/isocpp.org/forum/#!topic/std-proposals/eM9Fs9vdzU4)
* http://2013.cppnow.org/session/non-allocating-stdfuturepromise
* ["Survey of Error Handling" by N. Bolas](https://11080372623597421729.googlegroups.com/attach/a8bf61b2beb10bec/Survey%20of%20Error%20Handling.html?part=0.1&view=1&vt=ANaJVrGXbT5TGHEPTZWW_iduAUmJBNCyB6yvlV3L0LQk5eZ3dsCSBPSx0hql8fZ3MMCGjw-xBx8bIt6e4-4A0q_fE1U_7jREulA6RbE2Roh4sHOov8TUMtw)
* [Handling Disappointment in C++](http://www.open-std.org/jtc1/sc22/wg21/docs/papers/2015/p0157r0.html)

##### Submodule requirements:
 * config_ex

##### C++ In-The-Kernel Now!
##### Copyright © 2015 - 2024. Domagoj Saric. All rights reserved.
