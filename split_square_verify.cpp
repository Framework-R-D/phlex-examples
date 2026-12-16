#include <phlex/core/product_selector.hpp>
#include <phlex/model/node_name.hpp>
#include <phlex/module.hpp>

#include <cassert>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

  // Splitter for an unfold. The framework constructs one per parent cell from
  // the input product (the constructor signature is inspected to deduce the
  // expected number and types of input products), then iterates by threading
  // an opaque state value:
  //
  //   initial_value()  -> first state
  //   predicate(state) -> true while more children remain
  //   unfold(state)    -> { next state, emitted child product }
  class vector_splitter {
  public:
    explicit vector_splitter(std::vector<int> values) : values_{std::move(values)} {}

    static std::size_t initial_value() { return 0; }
    bool predicate(std::size_t i) const { return i < values_.size(); }
    std::pair<std::size_t, int> unfold(std::size_t i) const { return {i + 1, values_[i]}; }

  private:
    std::vector<int> values_;
  };

} // namespace

PHLEX_REGISTER_ALGORITHMS(m, config)
{
  using namespace phlex;

  auto const parent_layer = config.get<std::string>("parent_layer");
  auto const child_layer = config.get<std::string>("child_layer");
  auto const module_label = config.get<std::string_view>("module_label");

  m.unfold<vector_splitter>("split",
                            &vector_splitter::predicate,
                            &vector_splitter::unfold,
                            child_layer,
                            concurrency::unlimited)
    .input_family(product_selector{.creator = "input", .layer = parent_layer, .suffix = "numbers"})
    .output_product_suffixes("number");

  m.transform(
     "square", [](int n) { return n * n; }, concurrency::unlimited)
    .input_family({.creator = experimental::node_name::create(module_label, "split"),
                   .layer = child_layer,
                   .suffix = "number"})
    .output_product_suffixes("squared");

  m.observe(
     "verify", [](int sq) { assert(sq >= 0); }, concurrency::unlimited)
    .input_family({.creator = experimental::node_name::create(module_label, "square"),
                   .layer = child_layer,
                   .suffix = "squared"});
}
