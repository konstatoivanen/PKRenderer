#pragma once
#include "Core/Base/Containers/ArrayList.h"
#include "Core/Base/Types/Tuple.h"
#include "Core/Assets/Asset.h"
#include "Core/RHI/RHInterfaces.h"
#include "Core/Rendering/RenderingFwd.h"
#include "Core/Rendering/ShaderPropertyBlock.h"

namespace PK
{
    struct ShaderSelector
    {
        constexpr static const uint32_t MAX_DIRECTIVES = PKAssets::PK_ASSET_MAX_SHADER_DIRECTIVES;

        NameID pass = 0u;
        uint32_t count = 0u;
        const PropertyBlock* block = nullptr;
        NameID names[MAX_DIRECTIVES]{};
        int16_t values[MAX_DIRECTIVES]{};

        inline void SetPass(NameID name) { pass = name; }
        inline void SetBlock(const PropertyBlock* propertyBlock) { block = propertyBlock; }
        void SetDirective(NameID name, int16_t value);
        void Clear();
    };

    struct ShaderAsset : public Asset
    {
        constexpr static const uint32_t MAX_PASSES = PKAssets::PK_ASSET_MAX_SHADER_PASSES;
        constexpr static const uint32_t MAX_DIRECTIVES = MAX_PASSES * PKAssets::PK_ASSET_MAX_SHADER_DIRECTIVES;
        constexpr static const uint32_t MAX_DIRECTIVE_VALUES = MAX_DIRECTIVES * PKAssets::PK_ASSET_MAX_SHADER_DIRECTIVE_SIZE;

        ShaderAsset(const char* filepath);
        ~ShaderAsset() { ReleaseVariants(); }

        constexpr uint32_t GetPassCount() const { return m_passCount; }
        constexpr uint32_t GetRHICount() const { return (uint32_t)m_shaders.GetCount(); }
        
        bool TryGetPassIndex(NameID pass, uint32_t& outIndex) const;
        bool TryGetRHIIndex(const ShaderSelector& selector, uint32_t& outIndex) const;

        uint32_t GetPassIndex(NameID pass) const;
        uint32_t GetRHIIndex(const ShaderSelector& selector) const;
        
        inline uint32_t GetRHIIndex(NameID pass) const { return m_passes[GetPassIndex(pass)] & 0xFFFu; }

        inline const RHIShader* GetRHI(uint32_t index) const { return m_shaders[index].get(); }
        inline const RHIShader* GetRHI(const ShaderSelector& selector) const { return m_shaders[GetRHIIndex(selector)].get(); }

        const FixedFunctionShaderAttributes& GetFixedFunctionAttributes(NameID pass) const { return m_attributes[GetPassIndex(pass)]; }

        const ShaderPropertyLayout* GetStructLayout(NameID name) const;
        inline const ShaderPropertyLayout* GetStructLayoutAt(uint32_t index) const { return &m_structs[index].second; }

        const char* GetMetaInfo() const final;

    private:
        void ReleaseVariants();

        InlineArray<RHIShaderRef, 4ull> m_shaders;
        InlineArray<FixedFunctionShaderAttributes, 4ull> m_attributes;
        InlineList<Pair<NameID, ShaderPropertyLayout>, 1ull> m_structs;

        uint32_t m_passCount = 0u;
        NameID m_passNames[MAX_PASSES]{};
        NameID m_directiveNames[MAX_DIRECTIVES]{};
        
        uint32_t m_passes[MAX_PASSES]{};
        uint32_t m_directives[MAX_DIRECTIVES]{};
        int16_t  m_directiveValues[MAX_DIRECTIVE_VALUES]{};
    };

    template<>
    struct AssetTraits<ShaderAsset>
    {
        constexpr static const char* Extension = "*.pkshader";
    };
}
