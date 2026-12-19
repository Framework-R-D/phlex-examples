// Design5: registration of the fold algorithm.
//
// See README.md for some general comments about this example.

#include "find_hits_with_gaussians_design5.hpp"
#include "wire_hit_association.hpp"

#include <phlex/concurrency.hpp>
#include <phlex/configuration.hpp>
#include <phlex/core/product_selector.hpp>
#include <phlex/core/reference_resolution.hpp>
#include <phlex/module.hpp>

#include <stdexcept>
#include <string>

using namespace phlex;

namespace {
  void fold_hits(examples::hits_t& folded_hits,
                 examples::wire_hits_t& folded_wire_hits,
                 examples::hits_t const& roi_hits,
                 examples::wire_hits_t const& roi_wire_hits)
  {
    auto const offset = folded_hits.size();
    examples::fold_roi_hits_into_vector(folded_hits, roi_hits);
    // ROI hit references name the old collection; only the wire references can be forwarded.
    for (auto const& row : roi_wire_hits.rows()) {
      auto const index = row.right.token().element;
      if (not index or *index >= roi_hits.size()) {
        throw std::runtime_error("Wire association does not index a hit in its ROI");
      }
      folded_wire_hits.add(row.left, experimental::ref<recob::Hit>::local(offset + *index));
    }
  }
}

PHLEX_REGISTER_ALGORITHMS(m, config)
{
  auto const vector_of_wires_layer = config.get<std::string>("vector_of_wires_layer");
  auto const roi_layer = config.get<std::string>("roi_layer");
  auto const hits_creator = config.get<std::string>("hits_creator");
  auto const wires_creator = config.get<std::string>("wires_creator");
  auto const wire_suffix = config.get<std::string>("wire_suffix", "");
  auto const hits_suffix = config.get<std::string>("hits_suffix", "hits");
  auto const pairs_suffix = config.get<std::string>("pairs_suffix", "wire_hits");

  // ---------------------------------------------------------------
  // Fold:  roi -> spill
  // ---------------------------------------------------------------
  m.fold("fold_roi_hits_into_vector", fold_hits, concurrency::serial, vector_of_wires_layer)
    .input_family(
      product_selector{.creator = hits_creator, .layer = roi_layer, .suffix = "hits"},
      product_selector{.creator = hits_creator, .layer = roi_layer, .suffix = "wire_hits"})
    .output_product_suffixes(hits_suffix, pairs_suffix);

  product_selector const folded_hits{.creator = "fold_roi_hits_into_vector",
                                     .layer = vector_of_wires_layer,
                                     .suffix = experimental::suffix_t{hits_suffix}};
  m.observe("check_folded_wire_hits", examples::check_wire_hits, concurrency::serial)
    .input_family(folded_hits,
                  resolve<examples::wire_hits_t>({.creator = folded_hits.creator,
                                                  .layer = vector_of_wires_layer,
                                                  .suffix = experimental::suffix_t{pairs_suffix}},
                                                 {.creator = wires_creator,
                                                  .layer = vector_of_wires_layer,
                                                  .suffix = experimental::suffix_t{wire_suffix}},
                                                 folded_hits));
}
