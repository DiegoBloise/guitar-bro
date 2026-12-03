# GuitarBro

Editor de tablatura nativo para Windows e Linux, escrito em C++20 e Qt 6.

GuitarBro é um software livre e independente para criar, editar, importar e exportar
partituras e tablaturas. O projeto usa um modelo de dados único, adaptadores de formato e uma
interface nativa, com foco em portabilidade, legibilidade e extensibilidade.

## Estado atual (v0.2)

### Modelo e UI
- Modelo único `Score -> Track -> Measure -> Beat -> Note`.
- Renderizador de tablatura em `QPainter` (`TabWidget`).
- Janela principal com menu, toolbar, abrir/salvar/exportar e varredura de pastas.
- Partitura de demonstração ao iniciar.

### Formatos suportados
| Formato | Leitura | Escrita | Observações |
|---|---|---|---|
| `.gpx` (BCFZ/BCFS) | ✅ | ❌ | Container binário + `score.gpif` (IDs de compassos/vozes/beats/notas) |
| `.gpx` (ZIP) | ✅ | ❌ | `Content/score.gpif` via leitor ZIP+deflate próprio |
| MusicXML | ✅ | ✅ | `score-partwise`, notas, durações, acordes (`<chord/>`) |
| MIDI | ✅ | ✅ | Type 0/1, note on/off, conversão pitch → corda/casa |
| Tab ASCII | ✅ | ✅ | 6 linhas por compasso |
| JSON nativo | ✅ | ✅ | Formato próprio do GuitarBro |

Formatos legados de tablatura (`.gp3`, `.gp4`, `.gp5`, `.gp`), `.tg` e exportação PDF/PNG
estão no roadmap.

### Arquitetura de formatos

Todos os formatos são adaptadores do mesmo modelo:

```
core::Score (gb::Score)
   ├── io::gpx::{gpxfilesystem,gpifreader}
   ├── io::musicxmlio
   ├── io::midio
   ├── io::asciitabio
   ├── io::jsonio
   └── io::scoreio   (despacho por extensão/header)
```

A UI nunca conversa diretamente com um formato.

### Modo linha de comando (testes/CI)

```bash
# Inspecionar um arquivo
./build/GuitarBro --inspect tab.gpx

# Verificar uma pasta inteira (varredura recursiva)
./build/GuitarBro --scan /caminho/para/tabs

# Converter entre formatos suportados
./build/GuitarBro --convert tab.gpx saida.musicxml
```

## Próximas fases

1. **Edição**: clique para inserir nota, seleção, duração, undo/redo (`QUndoStack`).
2. **Playback**: FluidSynth + SoundFont livre.
3. **Formatos legados**: novos adaptadores no mesmo padrão.
4. **Exportação**: PDF, PNG.
5. **Efeitos e multitrack**: bends, slides, vibrato, compassos irregulares.

## Build no Bazzite/Kinoite (via distrobox)

O host não tem os headers de desenvolvimento do Qt 6, então usamos um container Fedora:

```bash
distrobox create --name guitarbro-dev --image quay.io/fedora/fedora:45 --yes
distrobox enter guitarbro-dev -- sudo dnf install -y gcc-c++ cmake ninja-build qt6-qtbase-devel
distrobox enter guitarbro-dev -- bash -lc '
  cd /var/home/fl4sh/Projects/guitarbro
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
  cmake --build build
'
./build/GuitarBro
```

Para Windows, o mesmo `CMakeLists.txt` serve; a CI pode usar `jurplel/install-qt-action`
e MSVC/MinGW. Para Linux, empacotar depois com Flatpak ou AppImage.
