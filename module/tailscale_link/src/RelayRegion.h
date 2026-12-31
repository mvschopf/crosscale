#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace tailscale {

// One of Tailscale's relay regions. The names are those of `tailscale netcheck`.
struct RelayRegion {
  uint16_t id;
  const char* name;
};

inline constexpr uint16_t DEFAULT_RELAY_REGION = 11;  // Sao Paulo

// Sorted by name, for the selection screen.
inline constexpr std::array<RelayRegion, 28> RELAY_REGIONS{{
    {14, "Amsterdam"},    {27, "Ashburn"},      {6, "Bengaluru"},     {12, "Chicago"},     {9, "Dallas"},
    {13, "Denver"},       {23, "Dubai"},        {4, "Frankfurt"},     {28, "Helsinki"},    {20, "Hong Kong"},
    {24, "Honolulu"},     {15, "Johannesburg"}, {8, "London"},        {17, "Los Angeles"}, {19, "Madrid"},
    {16, "Miami"},        {25, "Nairobi"},      {1, "New York City"}, {26, "Nuremberg"},   {18, "Paris"},
    {2, "San Francisco"}, {11, "São Paulo"},    {10, "Seattle"},      {3, "Singapore"},    {5, "Sydney"},
    {7, "Tokyo"},         {21, "Toronto"},      {22, "Warsaw"},
}};

// The position in RELAY_REGIONS. An unknown number gives the default region.
constexpr size_t relayRegionIndex(const uint16_t id) {
  size_t fallback = 0;
  for (size_t i = 0; i < RELAY_REGIONS.size(); ++i) {
    if (RELAY_REGIONS[i].id == id) return i;
    if (RELAY_REGIONS[i].id == DEFAULT_RELAY_REGION) fallback = i;
  }
  return fallback;
}

}  // namespace tailscale
