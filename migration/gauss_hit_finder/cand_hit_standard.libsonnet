// Default configuration of the cand_hit_standard module.
{
  cpp: 'cand_hit_standard_hof',

  // Input: wire_roi_data
  roi_creator: error 'cand_hit_standard: roi_creator must be set by the user',
  roi_layer: 'roi',

  roi_threshold: [6.0, 6.0, 6.0],
}
