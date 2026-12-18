#include <phlex/configuration.hpp>
#include <phlex/data_cell_index.hpp>
#include <phlex/identifier.hpp>
#include <phlex/source.hpp>

#include <stdexcept>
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
  auto const layer = config.get<identifier>("layer");

  m.provide([](data_cell_index const& id) { return checked_number(id); })
    .index_family(layer)
    .output_product("input", "i");
  m.provide([](data_cell_index const& id) { return -checked_number(id); })
    .index_family(layer)
    .output_product("input", "j");
}
