#include "wire_serialization.hpp"

#include "copied_from_larsoft_minor_edits/RawTypes.h"
#include "copied_from_larsoft_minor_edits/Wire.h"
#include "copied_from_larsoft_minor_edits/geo_types.h"
#include "copied_from_larsoft_minor_edits/sparse_vector.h"

#include <cstddef>
#include <fstream>
#include <ios>
#include <istream>
#include <iterator>
#include <limits>
#include <optional>
#include <ostream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
  template <typename T>
    requires std::is_trivially_copyable_v<T>
  std::ostream& write_binary(std::ostream& out, T const& value)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): Binary I/O accesses object bytes.
    return out.write(reinterpret_cast<char const*>(&value), sizeof(value));
  }

  template <typename T>
    requires(std::is_trivially_copyable_v<T> && !std::is_const_v<T>)
  std::istream& read_binary(std::istream& in, T& value)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): Binary I/O accesses object bytes.
    return in.read(reinterpret_cast<char*>(&value), sizeof(value));
  }

  bool read_range(std::istream& in, lar::sparse_vector<float>& signal_roi)
  {
    size_t offset = 0;
    size_t last = 0;
    read_binary(in, offset);
    read_binary(in, last);
    if (!in) {
      return false;
    }

    size_t num_values = 0;
    read_binary(in, num_values);
    if (!in) {
      return false;
    }

    if (std::cmp_greater(num_values, std::numeric_limits<std::streamsize>::max() / sizeof(float))) {
      return false;
    }
    std::vector<float> values(num_values);
    if (num_values > 0) {
      auto const bytes = static_cast<std::streamsize>(num_values * sizeof(float));
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): Binary I/O accesses object bytes.
      in.read(reinterpret_cast<char*>(values.data()), bytes);
      if (!in) {
        return false;
      }
    }

    signal_roi.add_range(offset, values);
    return true;
  }

  std::optional<recob::Wire> read_wire(std::istream& in)
  {
    raw::ChannelID_t channel = 0;
    read_binary(in, channel);
    if (!in) {
      return std::nullopt;
    }

    geo::View_t view = geo::kUnknown;
    read_binary(in, view);
    if (!in) {
      return std::nullopt;
    }

    size_t nominal_size = 0;
    read_binary(in, nominal_size);
    if (!in) {
      return std::nullopt;
    }

    size_t num_ranges = 0;
    read_binary(in, num_ranges);
    if (!in) {
      return std::nullopt;
    }

    lar::sparse_vector<float> signal_roi;
    signal_roi.resize(nominal_size);
    for (size_t i = 0; i < num_ranges; ++i) {
      if (!read_range(in, signal_roi)) {
        return std::nullopt;
      }
    }

    return recob::Wire(std::move(signal_roi), channel, view);
  }
}

bool write_wires_to_file(std::vector<recob::Wire> const& wires, std::string const& filename)
{
  std::ofstream out(filename, std::ios::binary);
  if (!out) {
    throw std::runtime_error("Failed to open file for writing: " + filename);
  }

  // Write number of wires
  size_t const num_wires = wires.size();
  write_binary(out, num_wires);

  for (auto const& wire : wires) {
    // Write channel ID
    raw::ChannelID_t const channel = wire.Channel();
    write_binary(out, channel);

    // Write view
    geo::View_t const view = wire.View();
    write_binary(out, view);

    // Write sparse vector data
    auto const& signal_roi = wire.SignalROI();
    size_t const nominal_size = signal_roi.size();
    write_binary(out, nominal_size);

    // Write number of ranges
    size_t const num_ranges = std::distance(signal_roi.begin_range(), signal_roi.end_range());
    write_binary(out, num_ranges);

    // Write each range
    for (auto range_it = signal_roi.begin_range(); range_it != signal_roi.end_range(); ++range_it) {
      // Write range offset and last
      size_t const offset = range_it->begin_index();
      size_t const last = range_it->end_index();
      write_binary(out, offset);
      write_binary(out, last);

      // Write number of values
      size_t const num_values = range_it->size();
      write_binary(out, num_values);

      // Write values
      if (num_values > 0) {
        if (std::cmp_greater(num_values,
                             std::numeric_limits<std::streamsize>::max() / sizeof(float))) {
          return false;
        }
        // Create a temporary vector to hold the values
        std::vector<float> values(range_it->begin(), range_it->end());
        auto const bytes = static_cast<std::streamsize>(num_values * sizeof(float));
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): Binary I/O accesses object bytes.
        out.write(reinterpret_cast<char const*>(values.data()), bytes);
      }
    }
  }
  out.close();
  return out.good();
}

std::optional<std::vector<recob::Wire>> read_wires_from_file(std::string const& filename)
{
  std::ifstream in(filename, std::ios::binary);
  if (!in) {
    throw std::runtime_error("Failed to open file for reading: " + filename);
  }

  std::vector<recob::Wire> wires;

  // Read number of wires
  size_t num_wires = 0;
  read_binary(in, num_wires);
  if (!in) {
    return std::nullopt;
  }

  wires.reserve(num_wires);

  for (size_t i = 0; i < num_wires; ++i) {
    auto wire = read_wire(in);
    if (!wire) {
      return std::nullopt;
    }
    wires.push_back(std::move(*wire));
  }
  return wires;
}
