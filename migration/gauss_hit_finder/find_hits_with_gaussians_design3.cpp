// See README.md for some general comments about this example.

#include "find_hits_with_gaussians_design3.hpp"

#include "copied_from_larsoft_minor_edits/Hit.h"
#include "copied_from_larsoft_minor_edits/HitFilterAlg.h"
#include "copied_from_larsoft_minor_edits/IPeakFitter.h"
#include "copied_from_larsoft_minor_edits/PeakFitterMrqdt.h"
#include "copied_from_larsoft_minor_edits/RawTypes.h" // raw::ChannelID_t
#include "copied_from_larsoft_minor_edits/Wire.h"
#include "copied_from_larsoft_minor_edits/geo_types.h" // geo::View_t, geo::SignalType, geo::WireID
#include "gaus.hpp"
#include "hit_candidate.hpp"
#include "legacy_hit_candidates.hpp"
#include "wire_roi_data.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iostream>
#include <iterator>
#include <limits>
#include <numbers>
#include <numeric>
#include <utility>
#include <vector>

namespace examples {

  // ---------------------------------------------------------------
  // First unfold: vector<Wire> -> individual Wire objects
  // ---------------------------------------------------------------

  unfold_wire_vector_design3::unfold_wire_vector_design3(std::vector<recob::Wire> const& wires) :
    begin_{wires.begin()}, end_{wires.end()}
  {
    // Probably eventually delete the following line
    // (or convert to logging utility)
    std::cout << "Finding hits with Gaussians (design 3)." << '\n';
  }

  unfold_wire_vector_design3::const_iterator unfold_wire_vector_design3::initial_value() const
  {
    return begin_;
  }

  bool unfold_wire_vector_design3::predicate(const_iterator current) const
  {
    return current != end_;
  }

  std::pair<unfold_wire_vector_design3::const_iterator, recob::Wire>
  unfold_wire_vector_design3::unfold(const_iterator current)
  {
    recob::Wire const& wire = *current;
    // Note this copies the Wire object.
    // We discussed this in May and did it intentionally.
    // We may revisit this decision later.
    return std::make_pair(++current, wire);
  };

  // ---------------------------------------------------------------
  // Second unfold: Wire -> individual wire_roi_data objects
  // ---------------------------------------------------------------

  unfold_wire_design3::unfold_wire_design3(recob::Wire const& wire) :
    wire_{wire}, n_ranges_{wire.SignalROI().n_ranges()}
  {
  }

  unfold_wire_design3::state_type unfold_wire_design3::initial_value() { return 0; }

  bool unfold_wire_design3::predicate(state_type current) const { return current < n_ranges_; }

  std::pair<unfold_wire_design3::state_type, wire_roi_data> unfold_wire_design3::unfold(
    state_type current) const
  {
    recob::Wire::RegionsOfInterest_t const& signalROI = wire_.SignalROI();

    // TODO. The plane number should come from the Geometry.
    // Geometry is not implemented yet for phlex so we just
    // set it to 0 for now. In the future, this will be derived
    // from the channel using the Geometry. The commented code
    // below is from the art version of GausHitFinder:
    //   std::vector<geo::WireID> wids = wireReadoutGeom.ChannelToWire(channel);
    //   geo::WireID wid = wids[0];
    //   plane = wid.Plane;
    geo::PlaneID::PlaneID_t const plane = 0;

    wire_roi_data data{.range = signalROI.range(current),
                       .channel = wire_.Channel(),
                       .view = static_cast<int>(wire_.View()),
                       .plane = plane};
    return std::make_pair(current + 1, std::move(data));
  }

  // ---------------------------------------------------------------
  // Transform: processes pre-computed merged hit candidates for a
  // single ROI and returns the hits found.
  //
  // This is the same algorithm as design2, except the
  // cand_hit_standard finding/merging step has been removed — the
  // merged candidates are provided as a separate input produced by
  // the upstream cand_hit_standard transform.
  // ---------------------------------------------------------------

  // NOLINTNEXTLINE(readability-function-size)
  std::vector<recob::Hit> find_hits_with_gaussians_design3(
    find_hits_with_gaussians_design3_cfg const& cfg,
    wire_roi_data const& roi_data,
    merge_hit_candidate_vec const& merged_candidates,
    PeakFitterMrqdt const& peak_fitter_mrqdt,
    HitFilterAlg const& hit_filter_alg)
  {
    std::vector<recob::Hit> hitstruct_vec;
    std::vector<recob::Hit> filthitstruct_vec;

    //#################################################
    //###    Set the charge determination method    ###
    //### Default is to compute the normalized area ###
    //#################################################
    std::function<double(double, double, double, double, int, int)> chargeFunc =
      [](double /* peakMean */,
         double peakAmp,
         double peakWidth,
         double areaNorm,
         int /* low */,
         int /* hi */) { return std::sqrt(2 * std::numbers::pi) * peakAmp * peakWidth / areaNorm; };

    //##############################################
    //### Alternative is to integrate over pulse ###
    //##############################################
    if (cfg.area_method == 0) {
      chargeFunc = [](double peakMean,
                      double peakAmp,
                      double peakWidth,
                      double /* areaNorm */,
                      int low,
                      int hi) {
        double charge(0);
        for (int sigPos = low; sigPos < hi; sigPos++) {
          charge += peakAmp * Gaus(sigPos, peakMean, peakWidth, false);
        }
        return charge;
      };
    }

    // --- Setting Channel Number and Signal type ---

    raw::ChannelID_t const channel = roi_data.channel;
    geo::PlaneID::PlaneID_t const plane = roi_data.plane;

    auto const& range = roi_data.range;

    // ROI start time
    auto const roiFirstBinTick = static_cast<raw::TDCtick_t>(range.begin_index());

    // ###########################################################
    // ### Merged hit candidates were computed by the upstream  ###
    // ### cand_hit_standard transform — use them directly.     ###
    // ###########################################################

    // #######################################################
    // ### Lets loop over the pulses we found on this wire ###
    // #######################################################

    for (auto const& mergedCands : merged_candidates) {
      auto const startT = static_cast<int>(mergedCands.front().start_tick);
      auto const endT = static_cast<int>(mergedCands.back().stop_tick);

      // ### Putting in a protection in case things went wrong ###
      // ### In the end, this primarily catches the case where ###
      // ### a fake pulse is at the start of the ROI           ###
      if (endT - startT < 5) {
        continue;
      }

      // Convert to legacy type for PeakFitterMrqdt
      auto const legacyCands = to_legacy_candidates(mergedCands);

      // #######################################################
      // ### Clearing the parameter vector for the new Pulse ###
      // #######################################################

      // === Setting The Number Of Gaussians to try ===
      int nGausForFit = static_cast<int>(mergedCands.size());

      // ##################################################
      // ### Calling the function for fitting Gaussians ###
      // ##################################################
      double chi2PerNDF(0.);
      int NDF(1);
      /*stand alone
            reco_tool::IPeakFitter::PeakParamsVec peakParamsVec(nGausForFit);
            */
      examples::IPeakFitter::PeakParamsVec peakParamsVec;

      // #######################################################
      // ### If # requested Gaussians is too large then punt ###
      // #######################################################
      if (mergedCands.size() <= cfg.max_multi_hit) {
        peak_fitter_mrqdt.findPeakParameters(
          range.data(), legacyCands, peakParamsVec, chi2PerNDF, NDF);

        // If the chi2 is infinite then there is a real problem so we bail
        if (!(chi2PerNDF < std::numeric_limits<double>::infinity())) {
          chi2PerNDF = 2. * cfg.chi2_ndf;
          NDF = 2;
        }
      }

      // #######################################################
      // ### If too large then force alternate solution      ###
      // ### - Make n hits from pulse train where n will     ###
      // ###   depend on the fhicl parameter fLongPulseWidth ###
      // ### Also do this if chi^2 is too large              ###
      // #######################################################
      if (mergedCands.size() > cfg.max_multi_hit || nGausForFit * chi2PerNDF > cfg.chi2_ndf) {
        int longPulseWidth = cfg.long_pulse_width_vec.at(plane);
        int nHitsThisPulse = (endT - startT) / longPulseWidth;

        if (nHitsThisPulse > cfg.long_max_hits_vec.at(plane)) {
          nHitsThisPulse = cfg.long_max_hits_vec.at(plane);
          longPulseWidth = (endT - startT) / nHitsThisPulse;
        }

        if (nHitsThisPulse * longPulseWidth < endT - startT) {
          nHitsThisPulse++;
        }

        int firstTick = startT;
        int lastTick = std::min(firstTick + longPulseWidth, endT);

        peakParamsVec.clear();
        nGausForFit = nHitsThisPulse;
        NDF = 1.;
        chi2PerNDF = chi2PerNDF > cfg.chi2_ndf ? chi2PerNDF : -1.;

        for (int hitIdx = 0; hitIdx < nHitsThisPulse; hitIdx++) {
          // This hit parameters
          double const ROIsumADC =
            std::accumulate(range.begin() + firstTick, range.begin() + lastTick, 0.);
          double const peakSigma = (lastTick - firstTick) / 3.;  // Set the width...
          double const peakAmp = 0.3989 * ROIsumADC / peakSigma; // Use gaussian formulation
          double const peakMean = (firstTick + lastTick) / 2.;

          // Store hit params
          examples::IPeakFitter::PeakFitParams_t peakParams{};

          peakParams.peakCenter = static_cast<float>(peakMean);
          peakParams.peakCenterError = static_cast<float>(0.1 * peakMean);
          peakParams.peakSigma = static_cast<float>(peakSigma);
          peakParams.peakSigmaError = static_cast<float>(0.1 * peakSigma);
          peakParams.peakAmplitude = static_cast<float>(peakAmp);
          peakParams.peakAmplitudeError = static_cast<float>(0.1 * peakAmp);

          peakParamsVec.push_back(peakParams);

          // set for next loop
          firstTick = lastTick;
          lastTick = std::min(lastTick + longPulseWidth, endT);
        }
      }

      // #######################################################
      // ### Loop through returned peaks and make recob hits ###
      // #######################################################

      int numHits(0);

      // Make a container for what will be the filtered collection
      std::vector<recob::Hit> filteredHitVec;

      float nextpeak(0);
      float prevpeak(0);
      float nextpeakSig(0);
      float prevpeakSig(0);
      float const nsigmaADC(2.0);
      float newright(0);
      float newleft(0);
      for (auto const& peakParams : peakParamsVec) {
        // Extract values for this hit
        float const peakAmp = peakParams.peakAmplitude;
        float const peakMean = peakParams.peakCenter;
        float const peakWidth = peakParams.peakSigma;

        //std::cout<<" ans hits "<<numHits<<" gaus "<<nGausForFit<<std::endl;

        //ANS get prev and next
        if (numHits == 0) {
          newleft = -9999;
          newright = 9999;
          nextpeak = 0;
          prevpeak = 0;
          nextpeakSig = 0;
          prevpeakSig = 0;
        }
        if (numHits < nGausForFit - 1) {
          nextpeak = (peakParamsVec.at(numHits + 1)).peakCenter;
          nextpeakSig = (peakParamsVec.at(numHits + 1)).peakSigma;
          //std::cout<<" ans size "<<peakParamsVec.size()<<" hit "<<numHits<<" next peak "<<nextpeak<<" sig "<<nextpeakSig<<std::endl;
        }
        if (numHits > 0) {
          prevpeak = (peakParamsVec.at(numHits - 1)).peakCenter;
          prevpeakSig = (peakParamsVec.at(numHits - 1)).peakSigma;
          //std::cout<<" ans size "<<peakParamsVec.size()<<"hit "<<numHits<<" prev peak "<<prevpeak<<" sig "<<prevpeakSig<<std::endl;
        }

        // Place one bit of protection here
        if (std::isnan(peakAmp)) {
          std::cout << "**** hit peak amplitude is a nan! Channel: " << channel
                    << ", start tick: " << startT << '\n';
          continue;
        }

        // Extract errors
        float const peakAmpErr = peakParams.peakAmplitudeError;
        float const peakMeanErr = peakParams.peakCenterError;
        float const peakWidthErr = peakParams.peakSigmaError;

        // ### Charge ###
        auto const charge = static_cast<float>(
          chargeFunc(peakMean, peakAmp, peakWidth, cfg.area_norms_vec.at(plane), startT, endT));

        auto const chargeErr =
          static_cast<float>(std::sqrt(std::numbers::pi) *
                             ((peakAmpErr * peakWidthErr) + (peakWidthErr * peakAmpErr)));

        // ### limits for getting sums
        auto const sumStartItr = range.begin() + startT;
        auto const sumEndItr = range.begin() + endT;

        //### limits for the sum of the Hit based on the gaussian peak and sigma
        auto HitsumStartItr = range.begin() + static_cast<std::ptrdiff_t>(peakMean) -
                              static_cast<std::ptrdiff_t>(nsigmaADC * peakWidth);
        auto HitsumEndItr = range.begin() + static_cast<std::ptrdiff_t>(peakMean) +
                            static_cast<std::ptrdiff_t>(nsigmaADC * peakWidth);

        if (nGausForFit > 1) {
          if (numHits > 0) {
            if ((peakMean - (nsigmaADC * peakWidth)) < (prevpeak + (nsigmaADC * prevpeakSig))) {
              float const difPeak = peakMean - prevpeak;
              float const weightpeak = prevpeakSig / (prevpeakSig + peakWidth);
              HitsumStartItr = range.begin() + static_cast<std::ptrdiff_t>(prevpeak) +
                               static_cast<std::ptrdiff_t>(difPeak * weightpeak);
              newleft = prevpeak + (difPeak * weightpeak);
            }
          }

          if (numHits < nGausForFit - 1) {
            if ((peakMean + (nsigmaADC * peakWidth)) > (nextpeak - (nsigmaADC * nextpeakSig))) {
              float const difPeak = nextpeak - peakMean;
              float const weightpeak = peakWidth / (nextpeakSig + peakWidth);
              HitsumEndItr = range.begin() + static_cast<std::ptrdiff_t>(peakMean) +
                             static_cast<std::ptrdiff_t>(difPeak * weightpeak);
              newright = peakMean + (difPeak * weightpeak);
            }
          }
        }

        //protection to avoid negative ranges
        if (newright - newleft < 0) {
          continue;
        }

        //avoid ranges out of ROI if it happens
        if (HitsumStartItr < sumStartItr) {
          HitsumStartItr = sumStartItr;
        }

        if (HitsumEndItr > sumEndItr) {
          HitsumEndItr = sumEndItr;
        }

        if (HitsumStartItr > HitsumEndItr) {
          continue;
        }

        // ### Sum of ADC counts
        double const ROIsumADC = std::accumulate(sumStartItr, sumEndItr, 0.);
        double const HitsumADC = std::accumulate(HitsumStartItr, HitsumEndItr, 0.);

        recob::Hit const hit(
          roi_data.channel,
          startT + roiFirstBinTick,
          endT + roiFirstBinTick,
          peakMean + static_cast<float>(roiFirstBinTick),
          peakMeanErr,
          peakWidth,
          peakAmp,
          peakAmpErr,
          static_cast<float>(ROIsumADC),
          static_cast<float>(HitsumADC),
          charge,
          chargeErr,
          static_cast<short>(nGausForFit),
          static_cast<short>(numHits),
          static_cast<float>(chi2PerNDF),
          NDF,
          static_cast<geo::View_t>(roi_data.view),
          // Geometry system for Phlex is not yet implemented,
          // so we just set signal type to 0 (kInduction) for now.
          geo::kInduction,
          // art::ServiceHandle<geo::WireReadout const>()->Get().SignalType(wire.Channel()),
          // wid also comes from the Geometry, which is not yet implemented, so we just set
          // it to a default value for now.
          geo::WireID());
        // wid);

        if (cfg.filter_hits) {
          filteredHitVec.push_back(hit);
        }

        // This loop will store ALL hits
        hitstruct_vec.push_back(hit);

        numHits++;
      } // <---End loop over gaussians

      // Should we filter hits?
      if (cfg.filter_hits && !filteredHitVec.empty()) {
        // #######################################################################
        // Is all this sorting really necessary?  Would it be faster to just loop
        // through the hits and perform simple cuts on amplitude and width on a
        // hit-by-hit basis, either here in the module (using fPulseHeightCuts and
        // fPulseWidthCuts) or in HitFilterAlg?
        // #######################################################################

        // Sort in ascending peak height
        // (I believe the preceding comment is incorrect. The sort below
        // is in descending order of peak height, not ascending.)
        std::ranges::sort(filteredHitVec, [](auto const& left, auto const& right) {
          return left.PeakAmplitude() > right.PeakAmplitude();
        });

        // Reject if the first hit fails the PH/wid cuts
        if (filteredHitVec.front().PeakAmplitude() < cfg.pulse_height_cuts.at(plane) ||
            filteredHitVec.front().RMS() < cfg.pulse_width_cuts.at(plane)) {
          filteredHitVec.clear();
        }

        // Now check other hits in the snippet
        if (filteredHitVec.size() > 1) {
          // The largest pulse height will now be at the front...
          float largestPH = filteredHitVec.front().PeakAmplitude();

          // Find where the pulse heights drop below threshold
          float threshold(cfg.pulse_ratio_cuts.at(plane));

          auto const smallHitItr =
            std::ranges::find_if(filteredHitVec, [largestPH, threshold](auto const& hit) {
              return hit.PeakAmplitude() < 8. && hit.PeakAmplitude() / largestPH < threshold;
            });

          // Shrink to fit
          if (smallHitItr != filteredHitVec.end()) {
            filteredHitVec.resize(std::distance(filteredHitVec.begin(), smallHitItr));
          }

          // Resort in time order
          std::ranges::sort(filteredHitVec, [](auto const& left, auto const& right) {
            return left.PeakTime() < right.PeakTime();
          });
        }

        // Copy the hits we want to keep to the filtered hit collection
        for (auto const& filteredHit : filteredHitVec) {
          if (!cfg.filter_hits || hit_filter_alg.IsGoodHit(filteredHit)) {
            filthitstruct_vec.push_back(filteredHit);
          }
        }
      }
    } //<---End loop over merged candidate hits

    if (cfg.filter_hits) {
      return filthitstruct_vec;
    }
    return hitstruct_vec;
  }

  // ---------------------------------------------------------------
  // Inner fold: collects hits from individual ROIs into a
  // per-wire vector  (roi layer -> wire layer)
  // ---------------------------------------------------------------
  void fold_roi_hits_design3(std::vector<recob::Hit>& hits,
                             std::vector<recob::Hit> const& hits_from_roi)
  {
    hits.insert(hits.end(), hits_from_roi.begin(), hits_from_roi.end());
  }

  // ---------------------------------------------------------------
  // Outer fold: collects per-wire hit vectors into the final
  // output vector  (wire layer -> spill layer)
  // ---------------------------------------------------------------
  void fold_hits_into_vector_design3(std::vector<recob::Hit>& hits,
                                     std::vector<recob::Hit> const& hits_from_wire)
  {
    hits.insert(hits.end(), hits_from_wire.begin(), hits_from_wire.end());
  }

} // end of examples namespace
