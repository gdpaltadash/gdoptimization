# Optimize (mod de Geode)

Mod de optimización para Geometry Dash (Windows) con las opciones del menú "Optimize".
Todas se configuran en **Geode → Optimize → Settings**.

| Opción | Qué hace |
|---|---|
| Potato Mode | Activa Low Detail, No Particles, No Glow, No Shaders y Skip Visual Triggers |
| Render Scale | Dibuja el nivel a menor resolución y lo estira (apaga los shaders si es < 1.0) |
| Low Detail | Fuerza el LDM del nivel y opcionalmente no carga objetos High Detail |
| Auto Low Detail | Si los FPS bajan del umbral, quita partículas/shaders/triggers visuales y baja la Render Scale |
| No Particles | No actualiza ni dibuja partículas |
| No Glow | Quita el glow de los objetos |
| No Shaders | Desactiva el ShaderLayer |
| Skip Visual Triggers | Ignora pulse, shake, shaders y BG effects |
| Particle Rate | % de partículas generadas |
| Fast Save | No guarda al minimizar (sí al cerrar) |
| Lag Spike Guard | Limita el delta time máximo por frame |
| Unfocused FPS | Limita los FPS sin foco |
| Smooth Frame Pacing | Timer de Windows a 1 ms y sin power throttling |
| Fast Level Load | Transiciones de fundido casi instantáneas |
| Fast Startup | Sin límite de FPS en la pantalla de carga |
| Large Audio Buffer | Buffer DSP de FMOD más grande (requiere reiniciar) |
| Thread Priority | Prioridad Normal / Above Normal / High |
| Discrete GPU | Pone GD en "Alto rendimiento" en la configuración gráfica de Windows (requiere reiniciar) |
| Frame Times | Overlay de FPS, ms y gráfica |
| Low FPS Pause | Pausa el nivel si los FPS caen por debajo del valor (0 = off) |

## Compilar

### Opción A: GitHub Actions (sin instalar nada)
1. Sube esta carpeta a un repositorio de GitHub.
2. La acción `.github/workflows/build.yml` compila sola; descarga el `.geode` desde la pestaña **Actions → Build Output**.

### Opción B: local
Necesitas Visual Studio 2022 (C++), CMake y Geode CLI + SDK (https://docs.geode-sdk.org/getting-started/).

```powershell
geode sdk install
geode sdk install-binaries
cmake -B build -A x64
cmake --build build --config RelWithDebInfo
```

El `.geode` resultante se copia solo a la carpeta `geode/mods` si Geode CLI tiene el perfil de GD configurado.

## Antes de compilar
- En `mod.json` cambia `id` y `developer` por los tuyos.
- `"gd": { "win": "2.209" }` y `"geode": "5.0.0"` deben coincidir exactamente con tu versión de GD y del SDK de Geode instalado.
