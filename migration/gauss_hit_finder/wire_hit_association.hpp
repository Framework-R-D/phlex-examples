#ifndef MIGRATION_GAUSS_HIT_FINDER_WIRE_HIT_ASSOCIATION_HPP
#define MIGRATION_GAUSS_HIT_FINDER_WIRE_HIT_ASSOCIATION_HPP

#include "copied_from_larsoft_minor_edits/Hit.h"
#include "copied_from_larsoft_minor_edits/Wire.h"

#include <phlex/core/resolved_association.hpp>
#include <phlex/model/association.hpp>
#include <phlex/model/handle.hpp>

#include <iostream>
#include <stdexcept>
#include <vector>

namespace examples {
  using wires_t = std::vector<recob::Wire>;
  using hits_t = std::vector<recob::Hit>;
  using wire_hits_t = phlex::experimental::association<recob::Wire, recob::Hit>;
  using resolved_wire_hits_t = phlex::experimental::resolved_association<recob::Wire, recob::Hit>;

  inline void check_wire_hits(phlex::handle<hits_t> hits, resolved_wire_hits_t const& wire_hits)
  {
    if (wire_hits.size() != hits->size()) {
      throw std::runtime_error("Expected one wire association per hit");
    }
    std::vector<bool> seen(hits->size());
    for (auto const& row : wire_hits) {
      auto const index = *row.right_token.element;
      if (seen.at(index) or row.right.get() != &hits->at(index)) {
        throw std::runtime_error("Wire association does not identify a distinct output hit");
      }
      if (row.left->Channel() != row.right->Channel()) {
        throw std::runtime_error("Associated wire and hit have different channels");
      }
      seen[index] = true;
    }
    std::cout << "Checked " << wire_hits.size() << " wire-hit pairs in spill "
              << hits.data_cell_index().number() << '\n';
  }
}

#endif // MIGRATION_GAUSS_HIT_FINDER_WIRE_HIT_ASSOCIATION_HPP
