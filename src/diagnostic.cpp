#include "stone/diagnostic.hpp"

namespace stone {

void Diagnostics::print(std::ostream& os) const {
    for (const auto& d : items_) {
        os << file_ << ':' << d.loc.line << ':' << d.loc.col << ": error: " << d.message << '\n';
    }
}

} // namespace stone
