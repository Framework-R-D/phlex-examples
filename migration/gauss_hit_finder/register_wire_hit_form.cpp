#include "wire_hit_association.hpp"
#include "wire_serialization.hpp"

#include <form/association_source_type.hpp>
#include <form/form_source_type_registry.hpp>
#include <phlex/core/reference_resolution.hpp>
#include <phlex/module.hpp>

#include <algorithm>
#include <fstream>
#include <string>

namespace {
  using namespace phlex;
  using namespace examples;

  void check_pairs(wire_hits_t const& pairs, std::size_t spill, bool snapshot)
  {
    auto const path =
      (snapshot ? "../" : "") + std::string{"wire_hit_pairs_"} + std::to_string(spill) + ".txt";
    std::vector<std::string> actual;
    actual.reserve(pairs.size());
    for (auto const& row : pairs.rows()) {
      if (not row.left.guard() or not row.right.guard()) {
        throw std::runtime_error("Missing persisted wire-hit target metadata");
      }
      actual.push_back(row.left.token().to_string() + " -> " + row.right.token().to_string() +
                       " | " + row.left.guard()->origin + " " +
                       std::to_string(row.left.guard()->size) + " | " + row.right.guard()->origin +
                       " " + std::to_string(row.right.guard()->size));
    }
    std::ranges::sort(actual);
    if (snapshot) {
      std::ofstream out{path};
      for (auto const& pair : actual) {
        out << pair << '\n';
      }
      out.close();
      if (not out) {
        throw std::runtime_error("Cannot write " + path);
      }
    } else {
      std::ifstream in{path};
      std::vector<std::string> expected;
      for (std::string line; std::getline(in, line);) {
        expected.push_back(std::move(line));
      }
      if (not in.eof() or actual != expected) {
        throw std::runtime_error("FORM wire-hit pairs differ from " + path);
      }
      std::cout << "Matched " << actual.size() << " stored wire-hit identities in spill " << spill
                << '\n';
    }
  }
}

PHLEX_REGISTER_ALGORITHMS(m, config)
{
  using namespace phlex;
  using namespace phlex::experimental;
  using namespace examples;
  form::experimental::register_form_vector_product_type<recob::Wire>();
  form::experimental::register_form_vector_product_type<recob::Hit>();
  form::experimental::register_form_association_type<wire_hits_t>();

  auto const mode = config.get<std::string>("mode");
  auto const creator = config.get<std::string>("creator");
  auto const hits_suffix = config.get<std::string>("hits_suffix");
  auto const pairs_suffix = config.get<std::string>("pairs_suffix");
  product_selector const pairs{
    .creator = creator, .layer = "spill", .suffix = suffix_t{pairs_suffix}};
  product_selector const hits{.creator = creator,
                              .layer = "spill",
                              .suffix = suffix_t{hits_suffix},
                              .type = make_type_id<hits_t>()};
  product_selector const wires{
    .creator = "wires", .layer = "spill", .suffix = "wires", .type = make_type_id<wires_t>()};
  if (mode == "force_wires") {
    // The output module alone does not cause an implicit provider to run.
    m.observe(
       "request_foreign_wires", [](wires_t const&) {}, concurrency::serial)
      .input_family(wires);
    return;
  }
  auto const test_case = config.get<std::string>("case");
  if (mode == "snapshot" or test_case == "complete" or test_case == "split") {
    auto const prefix = mode == "snapshot" ? "../snapshot_" : test_case + "_";
    m.observe(
       "capture_wire_contents",
       [prefix](handle<wires_t> product) {
         auto const path =
           prefix + "wire_contents_" + std::to_string(product.data_cell_index().number()) + ".dat";
         if (not write_wires_to_file(*product, path)) {
           throw std::runtime_error("Cannot write " + path);
         }
       },
       concurrency::serial)
      .input_family(wires);
  }
  if (mode == "snapshot" or mode == "unresolved") {
    m.observe(
       "check_stored_pairs",
       [snapshot = mode == "snapshot"](handle<wire_hits_t> product) {
         check_pairs(*product, product.data_cell_index().number(), snapshot);
       },
       concurrency::serial)
      .input_family(pairs);
  } else if (mode == "both" or mode == "missing") {
    m.observe(
       "check_restored_pairs",
       [](handle<hits_t> product, resolved_wire_hits_t const& view) {
         std::cout << "Entered resolved wire-hit observer\n";
         check_wire_hits(product, view);
         check_pairs(view.source(), product.data_cell_index().number(), false);
       },
       concurrency::serial)
      .input_family(hits, resolve<wire_hits_t>(pairs, wires, hits));
  } else if (mode == "hits") {
    using hit_side_t = resolved_association_side<recob::Wire, recob::Hit, association_side::right>;
    m.observe(
       "check_restored_hits",
       [](handle<hits_t> product, hit_side_t const& view) {
         std::vector<bool> seen(product->size());
         if (view.size() != product->size()) {
           throw std::runtime_error("Expected one wire association per restored hit");
         }
         for (auto const& row : view.rows()) {
           auto const index = row.right_token.element.value();
           if (seen.at(index) or row.target.get() != &product->at(index)) {
             throw std::runtime_error("Association does not identify a distinct restored hit");
           }
           seen[index] = true;
         }
         std::cout << "Resolved " << view.size() << " hit-only pairs in spill "
                   << product.data_cell_index().number() << '\n';
         check_pairs(view.source(), product.data_cell_index().number(), false);
       },
       concurrency::serial)
      .input_family(hits, resolve<wire_hits_t, association_side::right>(pairs, hits));
  } else {
    throw std::runtime_error("Unknown wire-hit round-trip mode: " + mode);
  }
}
