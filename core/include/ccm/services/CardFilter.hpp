#pragma once

// CardFilter - row matcher aligned with TableTemplate.tsx::applyFilter semantics.
// kept a single `filter` string in the table component and, before rendering,
// kept only the rows where *any* of the `tableFields` value-key columns
// (string- or number-typed) contained the filter as a substring. Boolean flag
// columns (foil / signed / altered / holo / firstEdition) were skipped because
// `typeof` was neither "string" nor "number".
//
// We replicate that logic here as free functions so the UI can stay dumb (it
// just owns a filter field and re-asks core which rows match).
//
// Differences worth knowing:
//   * The match is case-insensitive on **both** sides — the old JS path only lowercased
//     the cell value, leaving the filter as-typed, which made uppercase input
//     never match. Lowercasing the filter too is the obvious-intent fix and
//     keeps round-trip semantics for any filter the original UI would accept
//     (lowercase filters behave identically).
//   * An empty filter matches every row, exactly as in JS where every string
//     `.includes("")` returns true.

#include "ccm/domain/DigiBattle99Card.hpp"
#include "ccm/domain/JapanesePokemonCard.hpp"
#include "ccm/domain/MagicCard.hpp"
#include "ccm/domain/PokemonCard.hpp"
#include "ccm/domain/YuGiOhBandaiCard.hpp"
#include "ccm/domain/YuGiOhCard.hpp"

#include <string_view>

namespace ccm {

// Magic value-key columns from the MtgTable.tsx tableFields list:
//   name, set.name, language, condition, amount, note.
// Foil/Signed/Altered are bool-typed and intentionally excluded.
[[nodiscard]] bool matchesMagicFilter(const MagicCard& card,
                                      std::string_view filter);

// Pokemon value-key columns from PokemonTable.tsx tableFields list:
//   name, set.name, setNo, language, condition, amount, note, region.
// Holo/FirstEdition/Signed/Altered are bool-typed and excluded.
[[nodiscard]] bool matchesPokemonFilter(const PokemonCard& card,
                                        std::string_view filter);
[[nodiscard]] bool matchesYuGiOhFilter(const YuGiOhCard& card,
                                       std::string_view filter);

// Digi-Battle mirrors Pokemon searchable columns (includes setNo).
[[nodiscard]] bool matchesDigiBattle99Filter(const DigiBattle99Card& card,
                                             std::string_view filter);

// Bandai: name, set.name, setNo, rarity, language, condition, amount, note.
[[nodiscard]] bool matchesYuGiOhBandaiFilter(const YuGiOhBandaiCard& card,
                                             std::string_view filter);

// Japanese Pokemon mirrors Pokemon searchable columns (includes setNo).
[[nodiscard]] bool matchesJapanesePokemonFilter(const JapanesePokemonCard& card,
                                                std::string_view filter);

}  // namespace ccm
