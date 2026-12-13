#pragma once
//
// Guard for one call into a plugin DLL.
//
// A plugin must not throw an exception across the DLL border. If it does, the
// editor must still report the problem and roll the run back. This helper
// turns an exception into a false result and a short text.
//
// The header uses the C++ standard library only, so a test can use it without
// Qt.

#include <exception>
#include <string>

namespace f2 {

//! \brief Calls one plugin function and catches every exception
/*!
 * \param call  Function that returns true on success
 * \param error Receives the text of a caught exception; left empty otherwise
 * \return The result of call(), or false when call() threw an exception
 *
 * The function does not let an exception leave its body, so the editor keeps
 * control after a bad plugin call.
 */
template <typename Call>
bool guardedCall(Call&& call, std::string* error) noexcept
{
    try {
        return static_cast<bool>(call());
    } catch (const std::exception& exception) {
        if (error) {
            *error = exception.what();
            if (error->empty()) {
                *error = "exception with an empty message";
            }
        }
        return false;
    } catch (...) {
        if (error) {
            *error = "unknown exception";
        }
        return false;
    }
}

} // namespace f2
