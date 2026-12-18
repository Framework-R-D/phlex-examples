#include <phlex/configuration.hpp>
#include <phlex/data_cell_index.hpp>
#include <phlex/source.hpp>

#include <string>

using namespace phlex;

PHLEX_REGISTER_PROVIDERS(m, config)
{
  auto const layer = config.get<std::string>("layer");

  m.provide([](data_cell_index const& id) -> int { return id.number(); })
    .index_set(layer)
    .output_product("input", "i");
  m.provide([](data_cell_index const& id) -> int { return -id.number(); })
    .index_set(layer)
    .output_product("input", "j");
}
