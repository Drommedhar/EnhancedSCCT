from pathlib import Path

root = Path(__file__).parent
output = root.parent.parent / "src" / "features" / "pathtracing" / "pt_shader_sources.h"
files = sorted((*root.glob("*.hlsl"), *root.glob("*.hlsli")))
lines = ["#pragma once", "", "#include <cstddef>", "", "namespace pt::bk", "{",
         "    struct EmbeddedShaderSource { const char* path; const unsigned char* bytes; size_t size; };"]
for index, path in enumerate(files):
    data = path.read_bytes()
    lines.append(f"    inline constexpr unsigned char Source{index}[] = {{")
    for offset in range(0, len(data), 24):
        chunk = data[offset:offset + 24]
        lines.append("        " + ", ".join(f"0x{byte:02x}" for byte in chunk) + ",")
    lines.append("    };")
lines.append(f"    inline constexpr EmbeddedShaderSource EmbeddedShaderSources[{len(files)}] = {{")
for index, path in enumerate(files):
    lines.append(f'        {{"{path.name}", Source{index}, sizeof(Source{index})}},')
lines.extend(["    };", "}", ""])
output.write_text("\n".join(lines), encoding="ascii", newline="\n")
