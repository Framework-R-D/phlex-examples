#include <phlex/configuration.hpp>
#include <phlex/model/data_cell_index.hpp>
#include <phlex/source.hpp>

#include <stdexcept>
#include <string>
#include <utility>

using namespace phlex;

PHLEX_REGISTER_PROVIDERS(m, config)
{
  auto const layer = config.get<std::string>("layer");

  m.provide("cell_id",
            [](data_cell_index const& id) -> int {
              if (!std::in_range<int>(id.number())) {
                throw std::out_of_range{"Data-cell number exceeds the int range"};
              }
              return static_cast<int>(id.number());
            })
    .output_product("cell_info", "", experimental::identifier{layer});
}
