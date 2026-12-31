// End-to-end integration test exercising the public libraries on synthetic
// fixtures: create -> extract -> export -> import -> validate -> package ->
// install -> list. No proprietary files are used.

#include "sprite/Bundle.h"
#include "sprite/Diagnostics.h"
#include "sprite/EditorModel.h"
#include "sprite/Fs.h"
#include "sprite/GameImport.h"
#include "sprite/Image.h"
#include "sprite/PalFile.h"
#include "sprite/Project.h"
#include "sprite/Sha256.h"
#include "sprite/VariantPackage.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#ifndef UNI2_SPRITE_FIXTURE_DIR
#define UNI2_SPRITE_FIXTURE_DIR "tests/fixtures/synthetic"
#endif

using namespace uni2;

namespace {

int g_failures = 0;
int g_checks = 0;

#define IT_CHECK(expr) do { \
	++g_checks; \
	if (!(expr)) { ++g_failures; std::cerr << "  FAIL line " << __LINE__ << ": " #expr "\n"; } \
} while (0)

#define IT_REQUIRE(expr) do { \
	++g_checks; \
	if (!(expr)) { ++g_failures; std::cerr << "  REQUIRE line " << __LINE__ << ": " #expr "\n"; return 1; } \
} while (0)

std::string fixture(const std::string& name)
{
	return fs::join(UNI2_SPRITE_FIXTURE_DIR, name);
}

std::string tempRoot(const std::string& label)
{
	const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
	std::filesystem::path base = std::filesystem::temp_directory_path();
	const std::string path = (base / ("uni2-sprite-it-" + label + "-" +
		std::to_string(static_cast<long long>(now)))).string();
	std::string error;
	if (!fs::createDirectories(path, &error))
	{
		std::cerr << "cannot create temp root: " << error << "\n";
		return {};
	}
	return path;
}

bool loadFile(const std::string& path, std::vector<uint8_t>& out)
{
	std::string error;
	return fs::readFile(path, out, &error);
}

bool writeFile(const std::string& path, const std::vector<uint8_t>& data)
{
	std::string error;
	return fs::writeFile(path, data, &error);
}

} // namespace

int main()
{
	std::cout << "Uni2-ModSprites-Addon integration tests\n";
	const std::string root = tempRoot("workflow");
	IT_REQUIRE(!root.empty());
	const std::string assetsDir = fs::join(root, "assets");
	const std::string projectDir = fs::join(root, "project");
	const std::string exportsDir = fs::join(root, "exports");
	const std::string stagingDir = fs::join(root, "staging");
	const std::string outputRoot = fs::join(root, "out");
	const std::string uniRoot = fs::join(root, "UNI2-IM");
	std::string error;
	IT_REQUIRE(fs::createDirectories(assetsDir, &error));
	IT_REQUIRE(fs::createDirectories(exportsDir, &error));
	IT_REQUIRE(fs::createDirectories(stagingDir, &error));
	IT_REQUIRE(fs::createDirectories(uniRoot, &error));

	// The fixtures are copied to a staging "game assets" folder to mirror a
	// user pointing the editor at original files without touching them.
	for (const char* ext : { "cg", "pal", "pat", "ha6" })
	{
		const std::string name = std::string("chr000.") + ext;
		IT_REQUIRE(fs::copyFile(fixture(name), fs::join(assetsDir, name), &error));
	}
	const std::string originalCgSha = sha256FileHex(fs::join(assetsDir, "chr000.cg"));

	// 1. Create project and extract every sprite.
	CreateProjectOptions options;
	options.name = "Integration Workflow";
	options.projectDir = projectDir;
	options.cgPath = fs::join(assetsDir, "chr000.cg");
	options.palPath = fs::join(assetsDir, "chr000.pal");
	options.patPath = fs::join(assetsDir, "chr000.pat");
	options.ha6Path = fs::join(assetsDir, "chr000.ha6");
	Project project;
	IT_REQUIRE(createProject(options, project, &error));
	IT_CHECK(project.characterId == "chr000");
	IT_CHECK(project.characterName == "Hyde");
	IT_CHECK(project.catalog.sprites.size() == 3);
	IT_CHECK(project.catalog.sequences.size() == 1);
	IT_CHECK(integrityCheck(project, &error));

	ExtractionReport extraction;
	IT_REQUIRE(extractAll(project, false, extraction, &error));
	IT_CHECK(extraction.total == 3 && extraction.extracted == 3);
	IT_CHECK(extraction.skippedUnsupported == 0);
	for (int id = 0; id < 3; ++id)
	{
		IT_CHECK(fs::exists(fs::join(projectDir, "extracted/sprites/" + std::string(id < 10 ? "000" : "00") +
			std::to_string(id) + ".png")));
		IT_CHECK(fs::exists(fs::join(projectDir, "extracted/metadata/" + std::string(id < 10 ? "000" : "00") +
			std::to_string(id) + ".json")));
	}

	// 2. Reopen from disk and verify extracted images decode with exact indices.
	Project reopened;
	IT_REQUIRE(loadProject(projectDir, reopened, &error));
	IT_CHECK(reopened.name == "Integration Workflow");
	IT_CHECK(reopened.catalog.sprites[1].referenceCount == 1);
	for (int id = 0; id < 3; ++id)
	{
		IndexedImage original;
		IT_REQUIRE(loadOriginalSprite(reopened, id, original, &error));
		IT_CHECK(original.width == reopened.catalog.sprites[static_cast<size_t>(id)].width);
		IT_CHECK(original.height == reopened.catalog.sprites[static_cast<size_t>(id)].height);
		char name[32] = {};
		std::snprintf(name, sizeof(name), "%04d.png", id);
		IndexedImage fromPng;
		IT_REQUIRE(loadPngIndexed(fs::join(projectDir, "extracted/sprites/" + std::string(name)), fromPng, &error));
		IT_CHECK(fromPng.indices == original.indices);
		IT_CHECK(fromPng.width == original.width && fromPng.height == original.height);
		// Export a preview of every sprite.
		RgbaImage preview = indexedToRgba(fromPng, workingPngPalette(reopened).data(), false);
		IT_REQUIRE(savePngRgba(fs::join(exportsDir, std::string("preview_") + name), preview, &error));
	}

	// 3. Unmodified reconstruction must be byte-identical to the original.
	std::vector<uint8_t> rebuilt;
	ReconstructReport report;
	IT_REQUIRE(reconstructProjectCg(reopened, rebuilt, report, &error));
	IT_CHECK(report.unmodifiedByteIdentical);
	IT_CHECK(report.validationPassed);
	IT_CHECK(report.originalSha256 == originalCgSha);
	IT_CHECK(report.rebuiltSha256 == originalCgSha);
	std::vector<uint8_t> originalCg;
	IT_REQUIRE(loadFile(fixture("chr000.cg"), originalCg));
	IT_CHECK(rebuilt == originalCg);
	IT_CHECK(verifyProjectRoundTrip(reopened, &error));

	// 4. Edit sprites 0 and 2 through the PNG workflow (as an external editor).
	std::vector<int> editedIds = { 0, 2 };
	for (int id : editedIds)
	{
		char name[32] = {};
		std::snprintf(name, sizeof(name), "%04d.png", id);
		IndexedImage img;
		IT_REQUIRE(loadPngIndexed(fs::join(projectDir, "extracted/sprites/" + std::string(name)), img, &error));
		IT_CHECK(!img.indices.empty());
		img.indices[0] = 7;
		if (img.indices.size() > 10)
			img.indices[10] = 8;
		img.palette = workingPngPalette(reopened);
		const std::string staging = fs::join(stagingDir, std::string("edited_") + name);
		IT_REQUIRE(savePngIndexed(staging, img, &error));
		ImportResult imported;
		IT_REQUIRE(importSpriteFile(reopened, id, staging, false, imported, &error));
		IT_CHECK(imported.changed);
		IT_CHECK(imported.changedPixels == (img.indices.size() > 10 ? 2u : 1u));
	}
	IT_CHECK(isModified(reopened, 0));
	IT_CHECK(!isModified(reopened, 1));
	IT_CHECK(isModified(reopened, 2));
	IT_CHECK(modifiedSpriteIds(reopened) == editedIds);
	IT_CHECK(integrityCheck(reopened, &error));

	// 5. Reconstruct edited archive, validate and verify a second-pass round-trip.
	IT_REQUIRE(reconstructProjectCg(reopened, rebuilt, report, &error));
	IT_CHECK(report.validationPassed);
	IT_CHECK(!report.unmodifiedByteIdentical);
	IT_CHECK(report.editedSpriteIds == editedIds);
	IT_CHECK(report.changedBytes > 0);
	IT_CHECK(!report.changedRanges.empty());
	IT_CHECK(report.rebuiltBytes == fs::fileSize(fs::join(assetsDir, "chr000.cg")));
	IT_CHECK(verifyProjectRoundTrip(reopened, &error));
	IT_CHECK(report.originalSha256 == originalCgSha);
	IT_CHECK(report.rebuiltSha256 != originalCgSha);
	// Editing again must not change the original files in original/ or assets/.
	IT_CHECK(sha256FileHex(fs::join(projectDir, "original/chr000.cg")) == originalCgSha);
	IT_CHECK(sha256FileHex(fs::join(assetsDir, "chr000.cg")) == originalCgSha);

	// 6. Reopen the project: saved edits persist and rebuild identically.
	Project persisted;
	IT_REQUIRE(loadProject(projectDir, persisted, &error));
	IT_CHECK(modifiedSpriteIds(persisted) == editedIds);
	std::vector<uint8_t> rebuiltAgain;
	ReconstructReport reportAgain;
	IT_REQUIRE(reconstructProjectCg(persisted, rebuiltAgain, reportAgain, &error));
	IT_CHECK(rebuiltAgain == rebuilt);
	IT_CHECK(reportAgain.rebuiltSha256 == report.rebuiltSha256);

	// 7. Build a Type B variation package with an associated custom palette.
	std::vector<uint8_t> stockBytes;
	IT_REQUIRE(loadFile(fixture("chr000.pal"), stockBytes));
	PaletteSet stock;
	IT_REQUIRE(pal::loadStock(stockBytes, stock, &error));
	PaletteRow paletteRow = stock.rows[0];
	paletteRow.bytes[4] = 250;
	paletteRow.bytes[5] = 20;
	paletteRow.bytes[6] = 30;
	PaletteInfo paletteInfo;
	paletteInfo.name = "Integration Palette";
	paletteInfo.creator = "integration test";
	const std::string palettePath = fs::join(stagingDir, "integration.pal");
	IT_REQUIRE(writeFile(palettePath, pal::serializeFile(paletteRow, paletteInfo)));

	VariantPackageOptions packageOptions;
	packageOptions.outputRoot = outputRoot;
	packageOptions.id = "workflow-variant";
	packageOptions.name = "Workflow Variant";
	packageOptions.version = "1.2.0";
	packageOptions.author = "Integration Tests";
	packageOptions.description = "End-to-end variation package";
	packageOptions.paletteOverride = palettePath;
	VariantBuildResult build;
	IT_REQUIRE(buildVariantPackage(persisted, packageOptions, build, &error));
	IT_CHECK(build.characterId == "chr000");
	IT_CHECK(build.characterFolder == "Hyde");
	IT_CHECK(build.variantId == "workflow-variant");
	IT_CHECK(build.variantName == "Workflow Variant");
	IT_CHECK(build.manifestFormat == 2);
	IT_CHECK(build.spriteCount == 2);
	IT_CHECK(build.cgSha256 == report.rebuiltSha256);
	IT_CHECK(build.cgSize == rebuilt.size());
	IT_CHECK(build.paletteIncluded);
	IT_CHECK(fs::exists(build.manifestPath));
	IT_CHECK(fs::exists(build.cgPath));
	IT_CHECK(fs::exists(fs::join(build.packageDir, "palette.pal")));
	IT_CHECK(!fs::exists(fs::join(build.packageDir, "sprites/0000.png")));
	IT_CHECK(!fs::exists(fs::join(build.packageDir, "sprites/0002.png")));
	IT_CHECK(!fs::exists(fs::join(build.packageDir, "sprites/0001.png")));
	IT_CHECK(fs::exists(fs::join(build.packageDir, "sprites/chr000.cg")));
	std::vector<uint8_t> packagedCg;
	IT_REQUIRE(loadFile(build.cgPath, packagedCg));
	IT_CHECK(packagedCg == rebuilt);

	VariantValidation validation;
	IT_REQUIRE(validateVariantPackage(build.packageDir, validation, &error));
	IT_CHECK(validation.manifestFormat == 2);
	IT_CHECK(validation.hasPalette);
	IT_CHECK(validation.spriteIds == editedIds);
	IT_CHECK(validation.cgImages == 3);
	IT_CHECK(validation.targetPaths.size() == 1 && validation.targetPaths[0] == "data/chr000/chr000.cg");
	IT_CHECK(validation.version == "1.2.0");

	// 7b. Portable bundle workflow after re-importing a character from a game
	// folder, followed by a new variation build from the re-imported edits.
	const std::string gameRoot = fs::join(root, "game");
	const std::string gameCharacterDir = fs::join(gameRoot, "data/chr000");
	IT_REQUIRE(fs::createDirectories(gameCharacterDir, &error));
	for (const char* ext : { "cg", "pal", "pat", "ha6" })
	{
		const std::string name = std::string("chr000.") + ext;
		IT_REQUIRE(fs::copyFile(fixture(name), fs::join(gameCharacterDir, name), &error));
	}
	GameImportOptions gameImport;
	gameImport.gameRoot = gameRoot;
	gameImport.characterId = "chr000";
	gameImport.projectDir = fs::join(root, "reimported-project");
	gameImport.name = "Reimported Project";
	GameImportResult gameImportResult;
	IT_REQUIRE(importGameCharacter(gameImport, gameImportResult, &error));
	IT_CHECK(gameImportResult.source.source == "data");
	IT_CHECK(gameImportResult.sprites == 3 && gameImportResult.extracted == 3);
	IT_CHECK(sha256FileHex(fs::join(gameCharacterDir, "chr000.cg")) == originalCgSha);

	// Attach the custom palette to the project so the bundle carries it.
	IT_REQUIRE(setProjectPalette(persisted, palettePath, &error));
	BundleExportOptions bundleOptions;
	bundleOptions.outputPath = fs::join(root, "transfer-bundle");
	bundleOptions.format = "directory";
	BundleExportResult bundleExport;
	IT_REQUIRE(exportBundle(persisted, bundleOptions, bundleExport, &error));
	IT_CHECK(bundleExport.spriteCount == 3);
	IT_CHECK(bundleExport.modifiedCount == 2);
	IT_CHECK(bundleExport.paletteIncluded);
	IT_CHECK(fs::exists(fs::join(bundleOptions.outputPath, "palette/palette.pal")));

	// Edit one exported indexed PNG externally before re-importing.
	const std::string transferPng = fs::join(bundleOptions.outputPath, "sprites/0000.png");
	IndexedImage bundledImage;
	IT_REQUIRE(loadPngIndexed(transferPng, bundledImage, &error));
	IT_CHECK(!bundledImage.indices.empty());
	bundledImage.indices[0] = bundledImage.indices[0] == 9 ? static_cast<uint8_t>(10) : static_cast<uint8_t>(9);
	IT_REQUIRE(savePngIndexed(transferPng, bundledImage, &error));
	BundleInspectResult bundleInspect;
	IT_REQUIRE(inspectBundle(bundleOptions.outputPath, "directory", bundleInspect, &error));
	IT_CHECK(bundleInspect.modifiedSinceExport);
	IT_CHECK(bundleInspect.paletteIncluded);

	// Validate the bundle before importing: the externally edited PNG is
	// accepted with a hash warning (and the exact changed pixel count), and
	// validation leaves the project and bundle untouched.
	{
		const std::vector<int> editsBefore = modifiedSpriteIds(persisted);
		BundleValidationResult bundleValidation;
		IT_REQUIRE(validateBundle(persisted, bundleOptions.outputPath, "directory", false,
			bundleValidation, &error));
		IT_CHECK(bundleValidation.valid);
		IT_CHECK(bundleValidation.errorCount == 0);
		IT_CHECK(bundleValidation.warningCount >= 1);
		IT_CHECK(bundleValidation.characterId == "chr000");
		IT_CHECK(bundleValidation.spriteCount == 3);
		IT_CHECK(bundleValidation.validSpriteCount == 3);
		IT_CHECK(bundleValidation.invalidSpriteCount == 0);
		IT_REQUIRE(bundleValidation.sprites.size() == 3);
		IT_CHECK(!bundleValidation.sprites[0].hashMatches);
		IT_CHECK(bundleValidation.sprites[0].changedPixels >= 1);
		IT_CHECK(bundleValidation.sprites[0].representable);
		IT_CHECK(bundleValidation.sprites[1].hashMatches && bundleValidation.sprites[1].sizeMatches);
		IT_CHECK(bundleValidation.sprites[2].hashMatches && bundleValidation.sprites[2].sizeMatches);
		IT_CHECK(modifiedSpriteIds(persisted) == editsBefore);
		IT_CHECK(fs::exists(fs::join(bundleOptions.outputPath, "manifest.json")));
		IT_CHECK(fs::exists(fs::join(bundleOptions.outputPath, "sprites/0000.png")));
	}

	Project reimported;
	IT_REQUIRE(loadProject(gameImport.projectDir, reimported, &error));
	BundleImportOptions bundleImport;
	bundleImport.bundlePath = bundleOptions.outputPath;
	BundleImportResult bundleImportResult;
	IT_REQUIRE(importBundle(reimported, bundleImport, bundleImportResult, &error));
	IT_CHECK(bundleImportResult.edited == 2);
	IT_CHECK(bundleImportResult.unchanged == 1);
	IT_CHECK(bundleImportResult.reverted == 0);
	IT_CHECK(bundleImportResult.changedPixels > 0);
	IT_CHECK(bundleImportResult.palettePresent);
	IT_CHECK(bundleImportResult.paletteApplied);
	IT_CHECK(reimported.hasCustomPalette);
	IT_CHECK(reimported.customPalette.bytes[4] == paletteRow.bytes[4] &&
		reimported.customPalette.bytes[5] == paletteRow.bytes[5] &&
		reimported.customPalette.bytes[6] == paletteRow.bytes[6]);
	IT_CHECK(modifiedSpriteIds(reimported) == editedIds);
	IT_CHECK(integrityCheck(reimported, &error));

	BundleValidationResult bundleRevalidation;
	IT_REQUIRE(validateBundle(reimported, bundleOptions.outputPath, "directory", false,
		bundleRevalidation, &error));
	IT_CHECK(bundleRevalidation.valid);
	IT_CHECK(bundleRevalidation.errorCount == 0 && bundleRevalidation.warningCount >= 1);
	IT_CHECK(bundleRevalidation.validSpriteCount == 3);
	IT_CHECK(!bundleRevalidation.sprites[0].hashMatches);
	IT_CHECK(bundleRevalidation.sprites[0].changedPixels >= 1);

	std::vector<uint8_t> reimportedRebuilt;
	ReconstructReport reimportedReport;
	IT_REQUIRE(reconstructProjectCg(reimported, reimportedRebuilt, reimportedReport, &error));
	IT_CHECK(reimportedRebuilt != rebuilt);
	IT_CHECK(reimportedReport.rebuiltSha256 != report.rebuiltSha256);

	VariantPackageOptions reimportPackageOptions;
	reimportPackageOptions.outputRoot = fs::join(root, "out-reimported");
	reimportPackageOptions.id = "reimported-variant";
	reimportPackageOptions.name = "Reimported Variant";
	reimportPackageOptions.version = "1.0.0";
	reimportPackageOptions.author = "Integration Tests";
	VariantBuildResult reimportBuild;
	IT_REQUIRE(buildVariantPackage(reimported, reimportPackageOptions, reimportBuild, &error));
	IT_CHECK(reimportBuild.manifestFormat == 2);
	IT_CHECK(reimportBuild.spriteCount == 2);
	IT_CHECK(reimportBuild.cgSha256 == reimportedReport.rebuiltSha256);
	IT_CHECK(reimportBuild.paletteIncluded);
	VariantValidation reimportValidation;
	IT_REQUIRE(validateVariantPackage(reimportBuild.packageDir, reimportValidation, &error));
	IT_CHECK(reimportValidation.manifestFormat == 2);
	IT_CHECK(reimportValidation.cgSha256 == reimportedReport.rebuiltSha256);
	IT_CHECK(reimportValidation.hasPalette);

	// 7c. Generic palette-index diagnostics export from project and package.
	{
		DiagnosticsOptions projectOptions;
		projectOptions.outputDir = fs::join(root, "diagnostics-project");
		projectOptions.label = "Workflow";
		projectOptions.language = "pt-BR";
		projectOptions.createZip = true;
		DiagnosticsResult projectDiag;
		IT_REQUIRE(exportProjectDiagnostics(reimported, projectOptions, projectDiag, &error));
		IT_CHECK(projectDiag.sourceKind == "project");
		IT_CHECK(projectDiag.characterId == "chr000");
		IT_CHECK(projectDiag.spriteCount == 3);
		IT_CHECK(!projectDiag.usedIndexList.empty());
		IT_CHECK(projectDiag.maskCount == projectDiag.usedIndexList.size());
		IT_CHECK(fs::exists(fs::join(projectOptions.outputDir, "manifest.json")));
		IT_CHECK(fs::exists(fs::join(projectOptions.outputDir, projectDiag.diagnosticPalette)));
		IT_CHECK(fs::exists(projectDiag.zipPath));
		IT_CHECK(projectDiag.manifestSha256.size() == 64);
		IT_CHECK(projectDiag.overviewWidth == 2048);
		IT_CHECK(projectDiag.maskSheetWidth == 4096);
		IT_CHECK(projectDiag.paletteMode == "original");
		DiagnosticsResult duplicate;
		DiagnosticsOptions noOverwrite = projectOptions;
		noOverwrite.createZip = false;
		IT_CHECK(!exportProjectDiagnostics(reimported, noOverwrite, duplicate, &error));
		IT_CHECK(error.find("not empty") != std::string::npos);
		DiagnosticsOptions inside = projectOptions;
		inside.outputDir = fs::join(reimported.root, "inside-diag");
		inside.createZip = false;
		IT_CHECK(!exportProjectDiagnostics(reimported, inside, duplicate, &error));
		IT_CHECK(error.find("inside the source") != std::string::npos);

		DiagnosticsOptions packageOptions;
		packageOptions.outputDir = fs::join(root, "diagnostics-package");
		packageOptions.paletteMode = "active";
		packageOptions.createZip = true;
		packageOptions.zipPath = fs::join(root, "diagnostics-package.zip");
		DiagnosticsResult packageDiag;
		IT_REQUIRE(exportPackageDiagnostics(build.packageDir, packageOptions, packageDiag, &error));
		IT_CHECK(packageDiag.sourceKind == "package");
		IT_CHECK(packageDiag.sourceName == "Workflow Variant");
		IT_CHECK(packageDiag.characterId == "chr000");
		IT_CHECK(packageDiag.spriteCount == 3);
		IT_CHECK(packageDiag.paletteMode == "active");
		IT_CHECK(packageDiag.maskCount == packageDiag.usedIndexList.size());
		IT_CHECK(fs::exists(fs::join(packageOptions.outputDir, "layout.json")));
		IT_CHECK(fs::exists(fs::join(packageOptions.outputDir, "README.txt")));
		IT_CHECK(fs::exists(packageOptions.zipPath));
		IT_CHECK(packageDiag.zipBytes > 0);
		IT_CHECK(packageDiag.zipSha256 == sha256FileHex(packageOptions.zipPath));
		DiagnosticsOptions missingPkg = packageOptions;
		missingPkg.outputDir = fs::join(root, "diagnostics-missing");
		missingPkg.createZip = false;
		IT_CHECK(!exportPackageDiagnostics(fs::join(root, "no-such-package"), missingPkg, duplicate, &error));
		IT_CHECK(!error.empty());
	}

	// 8. Install into a fake UNI2-IM root and enumerate installed variations.
	std::string installedPath;
	IT_REQUIRE(installVariantPackage(build.packageDir, uniRoot, false, installedPath, &error));
	IT_CHECK(fs::exists(fs::join(installedPath, "manifest.json")));
	IT_CHECK(installedPath.find("Packs") != std::string::npos);
	IT_CHECK(installedPath.find("ModSprites") != std::string::npos);
	std::vector<InstalledVariantInfo> installed;
	IT_REQUIRE(listInstalledVariants(uniRoot, installed, &error));
	IT_REQUIRE(installed.size() == 1);
	IT_CHECK(installed[0].valid);
	IT_CHECK(installed[0].variantId == "workflow-variant");
	IT_CHECK(installed[0].variantName == "Workflow Variant");
	IT_CHECK(installed[0].characterId == "chr000");
	std::string again;
	IT_CHECK(!installVariantPackage(build.packageDir, uniRoot, false, again, &error));
	IT_REQUIRE(installVariantPackage(build.packageDir, uniRoot, true, again, &error));

	// 9. Invalid edits are refused and leave the saved project untouched.
	IndexedImage wrong;
	IT_REQUIRE(loadOriginalSprite(persisted, 1, wrong, &error));
	wrong.width = 15;
	ImportResult badImport;
	IT_CHECK(!importSpriteImage(persisted, 1, wrong, badImport, &error));
	IT_CHECK(!isModified(persisted, 1));
	IT_CHECK(modifiedSpriteIds(persisted) == editedIds);
	IT_REQUIRE(verifyProjectRoundTrip(persisted, &error));

	// 10. Tampered package is refused before installation.
	{
		VariantValidation bad;
		IT_CHECK(!validateVariantPackage(fs::join(build.packageDir, "does-not-exist"), bad, &error));
	}

	std::string cleanupError;
	fs::removeDirectoryRecursive(root, &cleanupError);
	std::cout << g_checks << " checks, " << g_failures << " failure(s)\n";
	return g_failures == 0 ? 0 : 1;
}
