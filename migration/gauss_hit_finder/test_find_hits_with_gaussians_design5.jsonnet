local roi_creator = 'unfold_cpp:unfold_wire_vector_to_roi';
{
  driver: {
    cpp: 'generate_layers',
    layers: {
      spill: { parent: 'job', total: 5, starting_number: 0 },
    },
  },
  sources: {
    wires_source: {
      cpp: 'wires_source',
      layer: 'spill',
    },
    cell_id_source: {
      cpp: 'find_hits_with_gaussians_cell_id_hof',
      layer: 'spill',
    },
  },
  modules: {

    unfold_cpp: import 'unfold.libsonnet',

    cand_hit_standard_cpp: (import 'cand_hit_standard.libsonnet') + {
      roi_creator: roi_creator,
    },

    find_hits_with_gaussians_design5_cpp:
      (import 'find_hits_with_gaussians_design5.libsonnet') + {
        roi_creator: roi_creator,
        cand_hit_finder: 'cand_hit_standard_cpp:cand_hit_standard',
      },

    fold_cpp: (import 'fold.libsonnet') + {
      hits_creator: 'find_hits_with_gaussians_design5_cpp:find_hits_with_gaussians_design5',
    },

    print_hits_to_file_cpp:
      (import 'print_hits_to_file.libsonnet') + {
        creator: 'fold_cpp:fold_roi_hits_into_vector',
        filename_prefix: 'hits_design5',
      },
  },
}
