// SPDX-License-Identifier: GPL-2.0-or-later
// Rasterization for Apex, Halo, Frequency and Chromatic: surfaces, accents and the
// preset-specific static layers. Called from rasterizeLayers().
#pragma once

#include "raster.hpp"

namespace tonearm {

bool isCollection(Composition c);

// Adjusts the artwork accent to the preset's character (before contrast checks).
void tuneCollectionAccent(const Style &s, LayerSet &set);

// Paints behind the card on the full canvas (shadows of non-rectangular cards, Halo's bloom).
void paintCollectionBackdrop(Image &surface, const Style &s, const LayerSet &set, float u);

// Fills the card image (card-local coordinates).
void paintCollectionCard(Image &card, const Style &s, const DisplayContent &c, const LayerSet &set, float u);

// Applies the card's silhouette mask (card-local) and edge highlight.
void maskCollectionCard(Image &card, const Layout &L);
void strokeCollectionCard(Image &card, const Style &s, const LayerSet &set, float u);

// Edge treatment drawn on the cover (and on the overlay kept above animated artwork).
void finishCollectionArt(Image &art, const Style &s, const LayerSet &set, float u);

// Seam, sleeves and meter colors.
void collectionLayers(const Style &s, const DisplayContent &c, LayerSet &set, float u);

} // namespace tonearm
