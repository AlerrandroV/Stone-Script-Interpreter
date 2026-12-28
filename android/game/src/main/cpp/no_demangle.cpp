// Turns a type's name into a readable one. The C++ library has it only for the
// message of a program that an exception ended, and it takes 100 KB: with this
// in its place, that message has the name as it is.
#include <cstddef>

extern "C" char* __cxa_demangle(const char*, char*, std::size_t*, int* status) {
    if (status) *status = -2;  // not a name it can read
    return nullptr;
}
