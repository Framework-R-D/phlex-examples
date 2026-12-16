#include "my_geometry.hpp"

#include <string>
#include <utility>

namespace examples {

  geometry::geometry(std::string geometry_name) : name_{std::move(geometry_name)} {}

  std::string const& geometry::name() const noexcept { return name_; }

  // NOLINTNEXTLINE(readability-convert-member-functions-to-static)
  auto geometry::x_bounds() const -> geometry::linear_bounds
  {
    return {.minimum = -20., .maximum = 20};
  }
  // NOLINTNEXTLINE(readability-convert-member-functions-to-static)
  auto geometry::y_bounds() const -> geometry::linear_bounds
  {
    return {.minimum = -30., .maximum = 30};
  }
  // NOLINTNEXTLINE(readability-convert-member-functions-to-static)
  auto geometry::z_bounds() const -> geometry::linear_bounds
  {
    return {.minimum = -100., .maximum = 100};
  }
}
