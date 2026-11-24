// Design5: registration of the fold algorithm.
//
// See README.md for some general comments about this example.

#include <string>

#include "phlex/concurrency.hpp"
#include "phlex/configuration.hpp"
#include "phlex/core/product_selector.hpp"
#include "phlex/module.hpp"

#include "find_hits_with_gaussians_design5.hpp"

using namespace phlex;

PHLEX_REGISTER_ALGORITHMS(m, config)
{
  auto const vector_of_wires_layer = config.get<std::string>("vector_of_wires_layer");
  auto const roi_layer = config.get<std::string>("roi_layer");
  auto const hits_creator = config.get<std::string>("hits_creator");

  // ---------------------------------------------------------------
  // Fold:  roi -> spill
  // ---------------------------------------------------------------
  m.fold("fold_roi_hits_into_vector",
         examples::fold_roi_hits_into_vector,
         concurrency::serial,
         vector_of_wires_layer)
    .input_family(product_selector{.creator = hits_creator, .layer = roi_layer});
}
