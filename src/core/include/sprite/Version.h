#pragma once

namespace uni2 {

constexpr const char* kProjectName = "Uni2-ModSprites-Addon";
constexpr const char* kVersion = "0.1.0";
constexpr const char* kGenerator = "Uni2-ModSprites-Addon 0.1.0";

constexpr int kProjectFormat = 1;
// Current packages embed only full .cg assets and sprite metadata; legacy
// format 1 packages with PNG previews remain readable and recompile to 2.
constexpr int kVariantManifestFormat = 2;
constexpr int kLegacyVariantManifestFormat = 1;

} // namespace uni2
