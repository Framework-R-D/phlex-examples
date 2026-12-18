// See README.md for some general comments about this example.

#include "copied_from_larsoft_minor_edits/CandHitStandard.h"
#include "copied_from_larsoft_minor_edits/HitFilterAlg.h"
#include "copied_from_larsoft_minor_edits/PeakFitterMrqdt.h"
#include "copied_from_larsoft_minor_edits/Wire.h"
#include "find_hits_with_gaussians_design0.hpp"

#include <phlex/core/reference_resolution.hpp>
#include <phlex/model/association.hpp>
#include <phlex/module.hpp>

#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace phlex;

namespace {
  using wires_t = std::vector<recob::Wire>;
  using hits_t = std::vector<recob::Hit>;
  using wire_hits_t = experimental::association<recob::Wire, recob::Hit>;
  using resolved_wire_hits_t = experimental::resolved_association<recob::Wire, recob::Hit>;

  void check_wire_hits(handle<hits_t> hits, resolved_wire_hits_t const& wire_hits)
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
    std::cout << "Design 0: checked " << wire_hits.size() << " wire-hit pairs in spill "
              << hits.data_cell_index().number() << '\n';
  }

  examples::find_hits_with_gaussians_design0_cfg main_cfg(configuration config)
  {
    return {.filter_hits = config.get<bool>("filter_hits"),
            .long_max_hits_vec = config.get<std::vector<int>>("long_max_hits_vec"),
            .long_pulse_width_vec = config.get<std::vector<int>>("long_pulse_width_vec"),
            .max_multi_hit = config.get<unsigned int>("max_multi_hit"),
            .area_method = config.get<int>("area_method"),
            .area_norms_vec = config.get<std::vector<double>>("area_norms_vec"),
            .chi2_ndf = config.get<double>("chi2_ndf"),
            .pulse_height_cuts = config.get<std::vector<float>>("pulse_height_cuts"),
            .pulse_width_cuts = config.get<std::vector<float>>("pulse_width_cuts"),
            .pulse_ratio_cuts = config.get<std::vector<float>>("pulse_ratio_cuts")};
  }

  std::vector<std::shared_ptr<examples::CandHitStandard>> make_cand_hit_standard_vec(
    configuration config)
  {
    auto finder_configs = config.get<configuration>("cand_hit_standard_configs");
    std::vector<std::shared_ptr<examples::CandHitStandard>> result(finder_configs.keys().size());
    for (auto const& key : finder_configs.keys()) {
      auto finder_config = finder_configs.get<configuration>(key);
      auto hit_finder = std::make_shared<examples::CandHitStandard>(
        examples::CandHitStandardCfg{.fRoiThreshold = finder_config.get<float>("roiThreshold")});
      unsigned int plane = finder_config.get<unsigned int>("Plane");
      if (plane >= result.size()) {
        std::cerr << "Error: plane number " << plane
                  << " is out of range for cand_hit_standard_vec of size " << result.size()
                  << std::endl;
        throw std::runtime_error("Invalid plane number");
      }
      result[plane] = std::move(hit_finder);
    }
    return result;
  }

  std::shared_ptr<examples::PeakFitterMrqdt> make_peak_fitter_mrqdt(configuration config)
  {
    auto fitter_config = config.get<configuration>("peak_fitter_mrqdt_config");
    return std::make_shared<examples::PeakFitterMrqdt>(
      examples::PeakFitterMrqdtCfg{.fMinWidth = fitter_config.get<double>("min_width"),
                                   .fMaxWidthMult = fitter_config.get<double>("max_width_mult"),
                                   .fPeakRange = fitter_config.get<double>("peak_range_fact"),
                                   .fAmpRange = fitter_config.get<double>("peak_amp_range")});
  }

  std::shared_ptr<examples::HitFilterAlg> make_hit_filter_alg(configuration config)
  {
    auto filter_config = config.get<configuration>("hit_filter_alg_config");
    return std::make_shared<examples::HitFilterAlg>(examples::HitFilterAlgCfg{
      .fMinPulseHeight = filter_config.get<std::vector<float>>("min_pulse_height"),
      .fMinPulseSigma = filter_config.get<std::vector<float>>("min_pulse_sigma")});
  }
}

PHLEX_REGISTER_ALGORITHMS(m, config)
{
  auto const layer = config.get<std::string>("layer");
  product_selector const wires_selector{.creator = "wires", .layer = layer, .suffix = ""};
  product_selector const hits_selector{
    .creator = "find_hits_with_gaussians_design0", .layer = layer, .suffix = "hits"};

  m.transform(
     "find_hits_with_gaussians_design0",
     [cfg = main_cfg(config),
      cand_hit_standard_vec = make_cand_hit_standard_vec(config),
      peak_fitter_mrqdt = make_peak_fitter_mrqdt(config),
      hit_filter_alg = make_hit_filter_alg(config)](handle<wires_t> wires) {
       auto [hits, wire_indices] = examples::find_hits_with_gaussians_design0(
         cfg, *wires, cand_hit_standard_vec, *peak_fitter_mrqdt, *hit_filter_alg);
       wire_hits_t wire_hits;
       for (std::size_t index = 0; index != wire_indices.size(); ++index) {
         wire_hits.add(experimental::ref_to(wires, wire_indices[index]),
                       experimental::ref<recob::Hit>::local(index));
       }
       return std::tuple{std::move(hits), std::move(wire_hits)};
     },
     concurrency::unlimited)
    .input_family(wires_selector)
    .output_product_suffixes("hits", "wire_hits");

  m.observe("check_wire_hits", check_wire_hits, concurrency::serial)
    .input_family(hits_selector,
                  resolve<wire_hits_t>(
                    {.creator = hits_selector.creator, .layer = layer, .suffix = "wire_hits"},
                    wires_selector,
                    hits_selector));
}
