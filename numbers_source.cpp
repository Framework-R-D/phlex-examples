#include <phlex/configuration.hpp>
#include <phlex/model/data_cell_index.hpp>
#include <phlex/source.hpp>

#include <stdexcept>
#include <string>
#include <utility>

using namespace phlex;

namespace {
  int checked_number(data_cell_index const& id)
  {
    if (!std::in_range<int>(id.number())) {
      throw std::out_of_range{"Data-cell number exceeds the int range"};
    }
    return static_cast<int>(id.number());
  }
}

PHLEX_REGISTER_PROVIDERS(m, config)
{
  auto const layer = config.get<std::string>("layer");

  m.provide("provide_i", [](data_cell_index const& id) { return checked_number(id); })
    .output_product("input", "i", experimental::identifier{layer});
  m.provide("provide_j", [](data_cell_index const& id) { return -checked_number(id); })
    .output_product("input", "j", experimental::identifier{layer});
}
