> Documento en español (es). La versión canónica en inglés está en [../MCP_INSTALLATION.md](../MCP_INSTALLATION.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Instalación de MCP

Los servidores MCP son procesos locales de stdio. Compílelos (o use el zip de release / AppImage) y apunte su cliente
MCP al ejecutable. Las herramientas de solo lectura nunca escriben; las de escritura están anotadas y validadas; las
instalaciones requieren `confirm=true`.

## 1. Obtener los binarios

- **AppImage de Linux**: descargue `Uni2-ModSprites-Addon-<version>-x86_64.AppImage` y ejecute el servidor MCP
  incluido directamente con el argumento `mcp` (`./Uni2-ModSprites-Addon-0.1.0-x86_64.AppImage mcp --list-tools`),
  o ejecute un servidor de dominio con `./Uni2-ModSprites-Addon-0.1.0-x86_64.AppImage uni2-mcp-variations --list-tools`.
  Si su cliente no puede ejecutar dentro del AppImage, extráigalo una vez con `--appimage-extract` y apunte el cliente
  a `squashfs-root/usr/bin/uni2-mcp` (o compile desde el código fuente). La documentación, las skills y la base de
  conocimiento están en `usr/share/doc/uni2-modsprites-addon/` dentro del AppDir extraído y el servidor MCP las
  descubre automáticamente.
- **Zip de Windows**: `Uni2-ModSprites-Addon-<version>-windows-x64.zip` contiene `uni2-mcp.exe` y los once
  servidores `uni2-mcp-<domain>.exe`.
- **Desde el código fuente**:
  ```bash
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
  cmake --build build
  ./build/uni2-mcp --list-tools
  ```

Use el servidor unificado `uni2-mcp` para las 51 herramientas, o un binario de dominio (`uni2-mcp-projects`,
`uni2-mcp-formats`, …) / `uni2-mcp --domain variations` para exponer al agente un conjunto de herramientas más
pequeño. El dominio `bundles` expone descubrimiento/importación del juego, exportación/validación/inspección/importación
de bundles de sprites editables y exportación de diagnósticos de índices de paleta (`uni2-mcp-bundles`).

## 2. Variables de entorno

| Variable | Efecto |
|---|---|
| `UNI2_SPRITE_KNOWLEDGE_ROOT` | Carpeta que contiene `index.json` (`<repo>/knowledge`; en caso contrario se descubre automáticamente) |
| `UNI2_SPRITE_STATE_DIR` | Carpeta base para el registro de auditoría MCP y las copias de seguridad de instalación |
| `UNI2_MCP_AUDIT_LOG` | Ruta explícita del registro de auditoría (cadena vacía o `--no-audit` desactiva el registro) |

## 3. Configuraciones de cliente

Los ejemplos listos para editar están en [mcp/](../mcp/):

- [mcp/claude_desktop_config.json](../mcp/claude_desktop_config.json)
- [mcp/vscode_mcp.json](../mcp/vscode_mcp.json)
- [mcp/cursor_mcp.json](../mcp/cursor_mcp.json)
- [mcp/codex_config.toml](../mcp/codex_config.toml)

Reemplace la ruta del ejecutable por su ubicación de compilación/instalación. Ejemplo (estilo Claude Desktop):

```json
{
  "mcpServers": {
    "uni2-modsprites-addon": {
      "command": "/home/you/Uni2-ModSprites-Addon/uni2-mcp",
      "args": [],
      "env": {
        "UNI2_SPRITE_KNOWLEDGE_ROOT": "/home/you/Uni2-ModSprites-Addon/knowledge"
      }
    }
  }
}
```

En Windows use `C:\\path\\uni2-mcp.exe` y barras invertidas dobles en JSON. Para un solo dominio:

```json
{
  "mcpServers": {
    "uni2-sprites": { "command": "C:\\tools\\uni2-mcp-sprites.exe", "args": [] }
  }
}
```

En el AppImage de Linux, invoque el despachador con `mcp` (o el nombre de un binario de dominio):

```json
{
  "mcpServers": {
    "uni2-modsprites-addon": {
      "command": "/home/you/Uni2-ModSprites-Addon-0.1.0-x86_64.AppImage",
      "args": ["mcp"]
    }
  }
}
```

La CLI (`cli`, p. ej. `...AppImage cli --help`), la herramienta de auditoría (`audit`) y todos los binarios `uni2-*`
incluidos usan el mismo despachador; `...AppImage --help` enumera los puntos de entrada.

## 4. Verificar

```bash
./build/uni2-mcp --list-tools | head
printf '%s\n' '{"jsonrpc":"2.0","id":1,"method":"tools/list"}' | ./build/uni2-mcp
```

Luego, desde su cliente, llame a `character_list` (espere 28 personajes) y a `knowledge_search` con la consulta `cg`
(espere hechos de formato); `mcp/schemas/index.json` registra las 51 herramientas y 11 dominios.

## 5. Registro de auditoría y privacidad

Las llamadas a herramientas añaden líneas JSON a `~/.local/state/Uni2-ModSprites-Addon/mcp-audit.jsonl` (Linux) o
`%LOCALAPPDATA%\Uni2-ModSprites-Addon\mcp-audit.jsonl` (Windows). Los argumentos `script_text` se redactan a longitud
y SHA-256. Inicie el servidor con `--no-audit` para desactivar el registro. Vea [AI_SECURITY.md](AI_SECURITY.md).

## 6. Solución de problemas

| Síntoma | Solución |
|---|---|
| El cliente no muestra herramientas | Ejecute `uni2-mcp --list-tools` directamente; compruebe la ruta configurada |
| `knowledge_*` devuelve "knowledge index not found" | Defina `UNI2_SPRITE_KNOWLEDGE_ROOT` en la carpeta `knowledge` (o raíz de instalación) que contiene `index.json` |
| Permiso denegado en Linux | `chmod +x uni2-mcp` |
| El cliente no puede iniciar el AppImage | Extráigalo (`./App.AppImage --appimage-extract`) y apunte a `squashfs-root/usr/bin/uni2-mcp` |
