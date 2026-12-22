{
  driver: {
    cpp: 'generate_layers',
    layers: {
      spill: { parent: 'job', total: 1, starting_number: 1 },
    },
  },
  sources: {
    numbers_source: {
      cpp: 'numbers_source',
      layer: 'spill',
    },
  },
  modules: {
    subtract: {
      py: 'subtract',
      input: [
        { creator: 'input', suffix: 'i', layer: 'spill' },
        { creator: 'input', suffix: 'j', layer: 'spill' },
      ],
      output: ['difference'],
    },
  },
}
