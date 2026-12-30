#include "McpInternal.h"

#include <set>

namespace uni2 {
namespace mcp {

void ToolRegistry::add(ToolSpec spec)
{
	for (const ToolSpec& existing : m_tools)
	{
		if (existing.name == spec.name)
			throw ToolFailure("duplicate MCP tool registration: " + spec.name);
	}
	if (spec.inputSchema.type != JsonValue::Type::Object)
		throw ToolFailure("tool " + spec.name + " inputSchema must be an object schema");
	if (spec.outputSchema.type != JsonValue::Type::Object)
		throw ToolFailure("tool " + spec.name + " outputSchema must be an object schema");
	m_tools.push_back(std::move(spec));
}

const ToolSpec* ToolRegistry::find(const std::string& name) const
{
	for (const ToolSpec& tool : m_tools)
		if (tool.name == name)
			return &tool;
	return nullptr;
}

std::vector<const ToolSpec*> ToolRegistry::all() const
{
	std::vector<const ToolSpec*> out;
	out.reserve(m_tools.size());
	for (const ToolSpec& tool : m_tools)
		out.push_back(&tool);
	return out;
}

std::vector<const ToolSpec*> ToolRegistry::forDomain(const std::string& domain) const
{
	std::vector<const ToolSpec*> out;
	for (const ToolSpec& tool : m_tools)
		if (domain.empty() || domain == "all" || tool.domain == domain)
			out.push_back(&tool);
	return out;
}

const std::vector<std::string>& allDomains()
{
	static const std::vector<std::string> domains = {
		"projects", "formats", "sprites", "animations", "palettes", "reconstruction",
		"characters", "variations", "bundles", "scripts", "knowledge"
	};
	return domains;
}

ToolRegistry ToolRegistry::build(const std::string& domainFilter)
{
	ToolRegistry registry;
	registerProjectTools(registry);
	registerFormatTools(registry);
	registerSpriteTools(registry);
	registerReconstructionTools(registry);
	registerCharacterTools(registry);
	registerVariationTools(registry);
	registerBundleTools(registry);
	registerScriptTools(registry);
	registerAnimationTools(registry);
	registerPaletteTools(registry);
	registerKnowledgeTools(registry);
	if (!domainFilter.empty() && domainFilter != "all")
	{
		bool known = false;
		for (const std::string& domain : allDomains())
			if (domain == domainFilter)
				known = true;
		if (!known)
			throw ToolFailure("unknown MCP domain: " + domainFilter);
		// Keep only the requested domain in the public registry by rebuilding
		// through a filtered copy (handlers close over nothing domain-wide).
		ToolRegistry filtered;
		for (ToolSpec tool : registry.m_tools)
		{
			if (tool.domain == domainFilter)
				filtered.add(std::move(tool));
		}
		return filtered;
	}
	return registry;
}

} // namespace mcp
} // namespace uni2
