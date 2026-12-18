#include "my_geometry.hpp"

#include <phlex/data_cell_index.hpp>
#include <phlex/source.hpp>

#include <string>

PHLEX_REGISTER_PROVIDERS(s, config)
{
  auto geometry_name = config.get<std::string>("geometry_name");
  s.provide([geometry_name](phlex::data_cell_index const& /* job */) -> examples::geometry {
     return examples::geometry{geometry_name};
   })
    .index_family("job")
    .output_product("input", "geometry");
}
