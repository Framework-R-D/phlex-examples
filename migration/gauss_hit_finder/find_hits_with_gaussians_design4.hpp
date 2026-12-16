#ifndef MIGRATION_GAUSS_HIT_FINDER_FIND_HITS_WITH_GAUSSIANS_DESIGN4_HPP
#define MIGRATION_GAUSS_HIT_FINDER_FIND_HITS_WITH_GAUSSIANS_DESIGN4_HPP

// Design4 has the same algorithm logic as design3 but splits the
// registration into four separate modules:
//   1. register_unfolds_design4.cpp       — both unfolds
//   2. register_cand_hit_standard.cpp     — cand_hit_standard transform, or
//      register_cand_hit_derivative.cpp   — cand_hit_derivative transform
//      (either candidate hit finder can be used; select one in the configuration)
//   3. register_find_hits_with_gaussians_design4.cpp — Gaussian fitting transform
//   4. register_folds_design4.cpp         — both folds
//
// This allows each piece to be swapped independently.

// See README.md for some general comments about this example.

// The following comment is exactly copied from the older version of
// GausHitFinder used with the "art" Framework (some parts of it are
// no longer relevant...).
//
////////////////////////////////////////////////////////////////////////
//
// GaussHitFinder class
//
// jaasaadi@syr.edu
//
//  This algorithm is designed to find hits on wires after deconvolution.
// -----------------------------------
// This algorithm is based on the FFTHitFinder written by Brian Page,
// Michigan State University, for the ArgoNeuT experiment.
//
//
// The algorithm walks along the wire and looks for pulses above threshold
// The algorithm then attempts to fit n-gaussians to these pulses where n
// is set by the number of peaks found in the pulse
// If the Chi2/NDF returned is "bad" it attempts to fit n+1 gaussians to
// the pulse. If this is a better fit it then uses the parameters of the
// Gaussian fit to characterize the "hit" object
//
// To use this simply include the following in your producers:
// gaushit:     @local::microboone_gaushitfinder
// gaushit:	@local::argoneut_gaushitfinder
////////////////////////////////////////////////////////////////////////

#include "copied_from_larsoft_minor_edits/Hit.h"
#include "copied_from_larsoft_minor_edits/HitFilterAlg.h"
#include "copied_from_larsoft_minor_edits/PeakFitterMrqdt.h"
#include "copied_from_larsoft_minor_edits/Wire.h"
#include "hit_candidate.hpp"
#include "wire_roi_data.hpp"

#include <cstddef>
#include <utility>
#include <vector>

namespace examples {

  // ---------------------------------------------------------------
  // First unfold: vector<Wire> -> individual Wire objects
  // ---------------------------------------------------------------
  class unfold_wire_vector_design4 {
  public:
    explicit unfold_wire_vector_design4(std::vector<recob::Wire> const& wires);

    using const_iterator = std::vector<recob::Wire>::const_iterator;

    const_iterator initial_value() const;
    bool predicate(const_iterator current) const;
    static std::pair<const_iterator, recob::Wire> unfold(const_iterator current);

  private:
    const_iterator begin_;
    const_iterator end_;
  };

  // ---------------------------------------------------------------
  // Second unfold: Wire -> individual wire_roi_data objects
  // ---------------------------------------------------------------
  class unfold_wire_design4 {
  public:
    explicit unfold_wire_design4(recob::Wire const& wire);

    using state_type = std::size_t; // index into signalROI ranges

    static state_type initial_value();
    bool predicate(state_type current) const;
    std::pair<state_type, wire_roi_data> unfold(state_type current) const;

  private:
    // The unfold object is intentionally non-assignable.
    recob::Wire const& wire_; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
    std::size_t n_ranges_;
  };

  // ---------------------------------------------------------------
  // Configuration for the Gaussian hit-fitting transform
  // ---------------------------------------------------------------
  struct find_hits_with_gaussians_design4_cfg {
    bool filter_hits;

    std::vector<int> long_max_hits_vec;    ///<Maximum number hits on a really long pulse train
    std::vector<int> long_pulse_width_vec; ///<Sets width of hits used to describe long pulses
    std::size_t max_multi_hit;             ///<maximum hits for multi fit
    int area_method;                       ///<Type of area calculation
    std::vector<double> area_norms_vec; ///<factors for converting area to same units as peak height
    double chi2_ndf;                    ///maximum Chisquared / NDF allowed for a hit to be saved

    std::vector<float> pulse_height_cuts;
    std::vector<float> pulse_width_cuts;
    std::vector<float> pulse_ratio_cuts;
  };

  // ---------------------------------------------------------------
  // Transform: processes pre-computed merged hit candidates for a
  // single ROI and returns the hits found.
  //
  // Both the wire_roi_data (from the second unfold) and the
  // merge_hit_candidate_vec (from cand_hit_standard) are provided
  // as separate inputs.
  // ---------------------------------------------------------------
  std::vector<recob::Hit> find_hits_with_gaussians_design4(
    find_hits_with_gaussians_design4_cfg const& cfg,
    wire_roi_data const& roi_data,
    merge_hit_candidate_vec const& merged_candidates,
    PeakFitterMrqdt const& peak_fitter_mrqdt,
    HitFilterAlg const& hit_filter_alg);

  // ---------------------------------------------------------------
  // Inner fold: collects hits from individual ROIs into a
  // per-wire vector  (roi layer -> wire layer)
  // ---------------------------------------------------------------
  void fold_roi_hits_design4(std::vector<recob::Hit>& hits,
                             std::vector<recob::Hit> const& hits_from_roi);

  // ---------------------------------------------------------------
  // Outer fold: collects per-wire hit vectors into the final
  // output vector  (wire layer -> spill layer)
  // ---------------------------------------------------------------
  void fold_hits_into_vector_design4(std::vector<recob::Hit>& hits,
                                     std::vector<recob::Hit> const& hits_from_wire);
}
#endif // MIGRATION_GAUSS_HIT_FINDER_FIND_HITS_WITH_GAUSSIANS_DESIGN4_HPP
