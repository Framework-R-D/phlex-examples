// Design5: registration of unfold algorithm that in one step
// unfolds from vector of wires to region of interest (roi).
//
// See README.md for some general comments about this example.

#include "find_hits_with_gaussians_design5.hpp"

#include <phlex/concurrency.hpp>
#include <phlex/configuration.hpp>
#include <phlex/core/product_selector.hpp>
#include <phlex/module.hpp>

#include <string>

using namespace phlex;

PHLEX_REGISTER_ALGORITHMS(m, config)
{
  auto const vector_of_wires_layer = config.get<std::string>("vector_of_wires_layer");
  auto const roi_layer = config.get<std::string>("roi_layer");
  auto const wires_creator = config.get<std::string>("wires_creator");
  auto const wire_suffix = config.get<std::string>("wire_suffix", "");

  // ---------------------------------------------------------------
  // Unfold:  spill -> roi
  // ---------------------------------------------------------------
  m.unfold<examples::unfold_wire_vector_to_roi>("unfold_wire_vector_to_roi",
                                                &examples::unfold_wire_vector_to_roi::predicate,
                                                &examples::unfold_wire_vector_to_roi::unfold,
                                                roi_layer,
                                                concurrency::unlimited)
    .input_family(product_selector{.creator = wires_creator,
                                   .layer = vector_of_wires_layer,
                                   .suffix = experimental::suffix_t{wire_suffix}});
}
