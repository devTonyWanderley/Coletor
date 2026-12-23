## Contexto de Retomada — Projeto Coletora (`C:\DEV\Coletor`)

### 1. Ecossistema (`C:\DEV\`)
- `top`: desktop (Qt/C++20) — descarga, filtro, DXF e MDT.
- `Serial`: ponte enxuta — transferência em lote com a estação.
- `Coletor` (branch `addAndroid` / `master`): coletora em campo no Android (Hotwav A18 Pro Max, `arm64-v8a`, SDK build `android-34`), usando a estação como sensor comandado e gravando a obra na memória do aparelho.

### 2. Protocolo validado fisicamente na Geodetic GD5
- Revisões: `main: 002-101126` | `edm: 211-126` | `ang: 015-024`
- Linha serial: `9600 8N1` (Windows Win32 e Android USB Host JNI já validados).
- Enquadramento: `<corpo><BCC 3 dígitos decimais em XOR><ETX 0x03><CR 0x0D><LF 0x0A>`
- Comandos validados (`PROTOCOLO/ponte_gd5.hpp`):
  - `C` (`C067<03><CR><LF>`): dispara medição no modo ativo.
  - `ACK` (`<06>006<03><CR><LF>`): confirmação nos dois sentidos.
  - Modos angulares: `Z10` (`H/V`), `Z12` (`HR`), `Z13` (`HL`).
  - Modos `SD`: `Z31` (*track*), `Z32` (rápida — testada e validada), `Z33` (repet. rápida), `Z34` (precisa), `Z35` (repet. precisa).
- Quadro completo decodificado (`PROTOCOLO/gd5_coleta.hpp/.cpp`):
  `?+00002772m0840050+0362609d+00002756t20+00+30111<03><CR><LF>`
  (`SD` em mm, `V` em `GGGMMSS`, `Hz` em `+GGGMMSS`, `HD` em mm, temp `°C`, constante prisma `mm`, `PPM`, `BCC` XOR).
- Orientação horizontal: `0SET`/`HOLD`/`HSET` são deslocamentos em software; a coletora calcula `offsetHz` na visada de ré.

### 3. Estrutura atual de `C:\DEV\Coletor`
- `COM/serial.hpp`, `COM/serial_win.cpp`, `COM/serial_android.cpp` (com `EscutarContinuo` e `EnviarComando`, compatível com `top` e `Serial`).
- `PROTOCOLO/ponte_gd5.hpp`, `PROTOCOLO/gd5_coleta.hpp`, `PROTOCOLO/gd5_coleta.cpp`.
- `android/AndroidManifest.xml`, `android/res/xml/device_filter.xml`.
- `main.cpp` (janela mínima Qt Widgets no Android testada com disparo `Z32 + C` e `ACK` automático).

### 4. Próximo passo
Estruturar o **`Nucleo/` da obra** (pasta da obra no armazenamento do Android, gravação segura em `.raw` + caderneta `.csv`, estação ocupada, cálculo de `offsetHz` na ré, irradiação com código/altura de prisma e exportação limpa para o `top`).
