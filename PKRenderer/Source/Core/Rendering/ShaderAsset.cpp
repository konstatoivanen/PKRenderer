#include "PrecompiledHeader.h"
#include <PKAssets/PKAssetLoader.h>
#include "Core/Base/Containers/PropertyBlock.h"
#include "Core/Base/Reflect.h"
#include "Core/CLI/Log.h"
#include "Core/RHI/RHInterfaces.h"
#include "Core/RHI/Layout.h"
#include "ShaderAsset.h"

namespace PK
{
    template<typename T>
    static bool TryFindIndex(const T* data, uint32_t count, T key, uint32_t& outIndex)
    {
        for (auto i = 0u; i < count; ++i)
        {
            if (data[i] == key)
            {
                outIndex = i;
                return true;
            }
        }

        outIndex = 0u;
        return false;
    }

    void ShaderSelector::SetDirective(NameID name, int16_t value)
    {
        auto index = 0u;

        if (TryFindIndex(names, count, name, index))
        {
            values[index] = value;
            return;
        }

        PK_DEBUG_FATAL_ASSERT(count < MAX_DIRECTIVES, "ShaderSelector directive count exceeds MAX_DIRECTIVES (%u)!", MAX_DIRECTIVES);

        names[count] = name;
        values[count++] = value;
    }

    void ShaderSelector::Clear()
    {
        pass = 0u;
        count = 0u;
        block = nullptr;
    }

    ShaderAsset::ShaderAsset(const char* filepath)
    {
        ReleaseVariants();

        PKAssets::PKAsset asset{};
        PK_FATAL_ASSERT(PKAssets::OpenAsset(filepath, &asset) == 0, "Failed to open asset at path: %s", filepath);
        PK_FATAL_ASSERT(asset.header->type == PKAssets::PKAssetType::Shader, "Trying to read a shader from a non shader file!");

        auto shader = PKAssets::ReadAsShader(&asset);
        auto base = asset.rawData;
        auto fileName = String::ToFilePathStem<64>(filepath);

        m_passCount = shader->passCount;
        m_attributes.Reserve(shader->passCount, false);
        m_shaders.Reserve(shader->variantCount, false);

        const auto* pPasses = shader->passes.Get(base);
        const auto* pVariants = shader->variants.Get(base);
        const auto* pDirectives = shader->directives.Get(base);
        const auto* pStructs = shader->structs.Get(base);

        for (auto passIndex = 0u; passIndex < shader->passCount; ++passIndex)
        {
            auto* pPass = pPasses + passIndex;

            m_attributes[passIndex] = {};
            m_attributes[passIndex].blending.srcColorFactor = pPass->attributes.blendSrcFactorColor;
            m_attributes[passIndex].blending.dstColorFactor = pPass->attributes.blendDstFactorColor;
            m_attributes[passIndex].blending.srcAlphaFactor = pPass->attributes.blendSrcFactorAlpha;
            m_attributes[passIndex].blending.dstAlphaFactor = pPass->attributes.blendDstFactorAlpha;
            m_attributes[passIndex].blending.colorOp = pPass->attributes.blendOpColor;
            m_attributes[passIndex].blending.alphaOp = pPass->attributes.blendOpAlpha;
            m_attributes[passIndex].blending.colorMask = (ColorMask)pPass->attributes.colorMask;
            m_attributes[passIndex].depthStencil.depthCompareOp = pPass->attributes.ztest;
            m_attributes[passIndex].depthStencil.depthWriteEnable = pPass->attributes.zwrite;
            m_attributes[passIndex].rasterization.cullMode = pPass->attributes.cull;
            m_attributes[passIndex].rasterization.rasterMode = pPass->attributes.rasterMode;
            m_attributes[passIndex].rasterization.overEstimation = pPass->attributes.overEstimation;
            m_attributes[passIndex].rasterization.depthBiasConstantFactor = pPass->attributes.zoffsets[0];
            m_attributes[passIndex].rasterization.depthBiasClamp = pPass->attributes.zoffsets[1];
            m_attributes[passIndex].rasterization.depthBiasSlopeFactor = pPass->attributes.zoffsets[2];
            m_attributes[passIndex].rasterization.depthBiasEnable =
                pPass->attributes.zoffsets[0] != 0.0f ||
                pPass->attributes.zoffsets[1] != 0.0f ||
                pPass->attributes.zoffsets[2] != 0.0f;

            m_passes[passIndex] = 0u;
            m_passes[passIndex] |= pPass->variantOffset & 0xFFFu;
            m_passes[passIndex] |= ((pPass->variantCount - 1u) & 0xFFu) << 12u;
            m_passes[passIndex] |= (pPass->directiveOffset & 0xFFu) << 20u;
            m_passes[passIndex] |= (pPass->directiveCount & 0xFu) << 28u;
            m_passNames[passIndex] = pPass->name;
        }

        for (auto directiveIndex = 0u; directiveIndex < shader->directiveCount; ++directiveIndex)
        {
            const auto* pDirective = pDirectives + directiveIndex;
            m_directives[directiveIndex] = 0u;
            m_directives[directiveIndex] |= pDirective->valueOffset & 0xFFFFu;
            m_directives[directiveIndex] |= (pDirective->valueCount & 0xFFu) << 16u;
            m_directives[directiveIndex] |= (pDirective->stride & 0xFFu) << 24u;
            m_directiveNames[directiveIndex] = pDirective->name;
        }

        if (shader->directiveValueCount > 0u)
        {
            memcpy(m_directiveValues, shader->directiveValues.Get(base), sizeof(int16_t) * shader->directiveValueCount);
        }

        if (shader->structCount > 0u)
        {
            m_structs.Resize(shader->structCount);

            for (auto i = 0u; i < shader->structCount; ++i)
            {
                auto* pStruct = pStructs + i;
                auto* pFields = pStruct->fields.Get(base);

                m_structs[i].first = pStruct->name;
                m_structs[i].second.ClearFast();
                m_structs[i].second.Reserve(pStruct->fieldCount + 1u);

                for (auto j = 0u; j < pStruct->fieldCount; ++j)
                {
                    m_structs[i].second.Add({ pFields[j].type, pFields[j].name, pFields[j].count });
                }

                m_structs[i].second.CalculateOffsetsAndStride();
            }
        }

        for (auto i = 0u; i < shader->variantCount; ++i)
        {
            const auto* pVariant = pVariants + i;
            const auto* pPass = pPasses + pVariant->passIndex;
            m_shaders[i] = RHI::CreateShader(base, pVariant, FixedString128("%s.%s%u", fileName.c_str(), pPass->name, i - pPass->variantOffset));
        }
        
        PKAssets::CloseAsset(&asset);
    }

    bool ShaderAsset::TryGetPassIndex(NameID pass, uint32_t& outPassIndex) const
    {
        if (pass == 0u)
        {
            outPassIndex = 0u;
            return true;
        }

        return TryFindIndex(m_passNames, m_passCount, pass, outPassIndex);
    }

    bool ShaderAsset::TryGetRHIIndex(const ShaderSelector& selector, uint32_t& outIndex) const
    {
        auto passIndex = 0u;
        auto isValid = TryGetPassIndex(selector.pass, passIndex);

        outIndex = 0u;

        if (isValid)
        {
            const auto pass = m_passes[passIndex];
            const auto directiveOffset = (pass >> 20u) & 0xFFu;
            const auto directiveCount = pass >> 28u;
            auto explicitCount = selector.count;

            outIndex = pass & 0xFFFu;

            for (auto i = directiveOffset; i < directiveOffset + directiveCount; ++i)
            {
                const auto name = m_directiveNames[i];

                auto valueIndex = 0u;
                auto explicitIndex = 0u;
                auto directiveValue = (int16_t)0;

                if (TryFindIndex(selector.names, selector.count, name, explicitIndex))
                {
                    directiveValue = selector.values[explicitIndex];
                    explicitCount--;
                }
                else if (!selector.block || !selector.block->TryGet(name, directiveValue))
                {
                    continue;
                }

                const auto dir = m_directives[i];
                const auto valOffset = dir & 0xFFFFu;
                const auto valCount = (dir >> 16u) & 0xFFu;
                const auto stride = dir >> 24u;
                
                isValid &= TryFindIndex(m_directiveValues + valOffset, valCount, directiveValue, valueIndex);

                outIndex += valueIndex * stride;
            }

            isValid &= !explicitCount;
        }

        return isValid;
    }

    uint32_t ShaderAsset::GetPassIndex(NameID pass) const
    {
        auto index = 0u;
        PK_DEBUG_WARNING_ASSERT(TryGetPassIndex(pass, index), "Shader '%s' does not support pass '%s'!", GetFileName(), pass.c_str());
        return index;
    }

    uint32_t ShaderAsset::GetRHIIndex(const ShaderSelector& selector) const
    {
        auto index = 0u;
        PK_DEBUG_WARNING_ASSERT(TryGetRHIIndex(selector, index), "Shader '%s' failed to resolve pass '%s'!", GetFileName(), selector.pass.c_str());
        return index;
    }

    const ShaderPropertyLayout* ShaderAsset::GetStructLayout(NameID name) const
    {
        for (auto i = 0u; i < m_structs.GetCount(); ++i)
        {
            if (m_structs[i].first == name)
            {
                return &m_structs[i].second;
            }
        }

        return nullptr;
    }

    const char* ShaderAsset::GetMetaInfo() const
    {
        static FixedString<2048> meta;
        meta.Clear();
        meta.Append("Asset Metadata: \n");
        meta.Append("   Type: Shader\n");
        meta.AppendFormat("   Name: %s \n", GetFileName());

        for (auto i = 0u; i < m_structs.GetCount(); ++i)
        {
            meta.AppendFormat("\nStruct %s:\n", m_structs[i].first.c_str());

            for (const auto& prop : m_structs[i].second)
            {
                meta.AppendFormat("   %s,%s,%u,%u\n", prop.name.c_str(), String::To(prop.format), prop.count, prop.offset);
            }
        }

        meta.Append("\nVariants:\n");

        for (auto p = 0u; p < m_passCount; ++p)
        {
            const auto pass = m_passes[p];
            const auto offset = pass & 0xFFFu;
            const auto count = ((pass >> 12u) & 0xFFu) + 1u;
            const auto directiveOffset = (pass >> 20u) & 0xFFu;
            const auto directiveCount = (pass >> 28u) & 0xFu;

            meta.AppendFormat("\nPass: %s\n", m_passNames[p].c_str());

            for (auto j = 0u; j < count; ++j)
            {
                meta.AppendFormat("   Variant: %u\n", offset + j);
                meta.Append("       Directives:");

                for (auto d = directiveOffset; d < directiveOffset + directiveCount; ++d)
                {
                    const auto directive = m_directives[d];
                    const auto valueCount = (directive >> 16u) & 0xFFu;
                    const auto stride = (directive >> 24u) & 0xFFu;
                    const auto valueIndex = (directive & 0xFFFFu) + (j / stride) % valueCount;
                    meta.AppendFormat(" %s=%i", m_directiveNames[d].c_str(), (int32_t)m_directiveValues[valueIndex]);
                }

                meta.Append('\n');

                const auto* shader = m_shaders[offset + j].get();

                meta.Append("       Vertex Attributes:\n");

                for (const auto& element : shader->GetVertexLayout())
                {
                    meta.AppendFormat("         %s, %u, %u\n", element.name.c_str(), element.location, (uint32_t)element.format);
                }

                meta.Append("       Parameters:\n");

                for (const auto& element : shader->GetParameterLayout())
                {
                    auto type = ReflectEnum<Uniform>::ToString(element.type);
                    meta.AppendFormat("         %s:%s, %u, %u\n", type, element.name.c_str(), element.offset, element.count);
                }
            }
        }

        return meta.c_str();
    }

    void ShaderAsset::ReleaseVariants()
    {
        for (auto i = 0u; i < m_shaders.GetCount(); ++i)
        {
            m_shaders[i] = nullptr;
        }

        m_shaders.Clear();
    }
}
