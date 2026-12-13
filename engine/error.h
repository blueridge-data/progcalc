#pragma once

#include <stdexcept>

namespace progcalc
{

// An expression that can't be read or evaluated. The message is shown to the user as it is.
class Error : public std::runtime_error
{
  public:
    using std::runtime_error::runtime_error;
};

} // namespace progcalc
