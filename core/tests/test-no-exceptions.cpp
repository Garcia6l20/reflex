#include <reflex/meta.hpp>

namespace probe
{
struct mark
{
};

struct fields
{
  [[= mark{}]] int marked = 0;
  int : 3;
  [[= mark{}]] int bits : 3 = 0;

  template <typename T> void generic(T);
};

consteval int count(auto predicate)
{
  int total = 0;
  for(auto m : members_of(^^fields, std::meta::access_context::unchecked()))
  {
    total += predicate(m) ? 1 : 0;
  }
  return total;
}
}

static_assert(probe::count(std::meta::is_function_template) == 1);
static_assert(probe::count([](auto m) { return is_bit_field(m) and not has_identifier(m); }) == 1);
static_assert(probe::count([](auto m) { return reflex::meta::has_annotation(m, ^^probe::mark); })
              == 2);
