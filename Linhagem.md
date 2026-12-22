# Linhagem e Protocolo Validado — Projeto Coletora

## Papel no ecossistema (`C:\DEV\`)
- `top`: escritório (desktop) — descarga, filtro, geração de DXF e MDT.
- `Serial`: ponte enxuta — envio e recebimento de arquivos em lote com a estação.
- `Coletora`: operação em campo (Android) — a obra vive na memória do celular/tablet e a estação atua como sensor comandado.

## Evolução do motor serial (`COM/serial.hpp`)
1. Origem em `C:\DEV\top` (primeira versão).
2. Aprimoramento em `C:\DEV\Serial` (Windows Win32 e Android USB Host).
3. Expansão aditiva em `C:\DEV\Coletor` (`EscutarContinuo` e `EnviarComando`), preservando as assinaturas em lote (`ListarPortas`, `EscutarLivres`, `Enviar`, `EnviarParaLivres`) e isolando o meio físico para futura troca por Bluetooth ou rádio.

## Hardware validado na bancada
- Equipamento: **Geodetic GD5**
- Revisões: `main: 002-101126` | `edm: 211-126` | `ang: 015-024`
- Linha serial: `9600 8N1` (sem paridade, 1 stop bit)
- Enquadramento: `<corpo><BCC 3 dígitos decimais><ETX 0x03><CR 0x0D><LF 0x0A>`
- Cálculo do `BCC`: **XOR byte a byte** sobre todos os bytes de `<corpo>`, formatado com 3 dígitos decimais (`%03u`).

## Comandos unitários validados fisicamente (`Protocolo/ponte_gd5.hpp`)
Varredura `Z00`..`Z59` + comandos de controle testados na `COM3`:

| Comando | Corpo | Quadro enviado | Função confirmada |
| --- | --- | --- | --- |
| `DispararMedicao` | `C` | `C067<03><CR><LF>` | Inicia medição no modo ativo e envia leitura |
| `ConfirmarAck` | `0x06` | `<06>006<03><CR><LF>` | Confirmação (`ACK`) nos dois sentidos |
| `ModoAnguloHV` | `Z10` | `Z10091<03><CR><LF>` | Modo angular `H/V` (sem EDM) |
| `ModoAnguloHR` | `Z12` | `Z12089<03><CR><LF>` | Modo angular `HR` (sem EDM) |
| `ModoAnguloHL` | `Z13` | `Z13088<03><CR><LF>` | Modo angular `HL` (sem EDM) |
| `ModoSdTrack` | `Z31` | `Z31088<03><CR><LF>` | Distância inclinada `SD` contínua (*track*) |
| `ModoSdRapida` | `Z32` | `Z32091<03><CR><LF>` | Distância inclinada `SD` rápida (*coarse/loose*) |
| `ModoSdRepetRapida` | `Z33` | `Z33090<03><CR><LF>` | Distância inclinada `SD` repetição rápida |
| `ModoSdPrecisa` | `Z34` | `Z34093<03><CR><LF>` | Distância inclinada `SD` precisa (*accurate*) |
| `ModoSdRepetPrecisa` | `Z35` | `Z35092<03><CR><LF>` | Distância inclinada `SD` repetição precisa |

Códigos ausentes/sem `ACK` nessa revisão: `Z11`, demais `Z00`..`Z59` fora da lista acima, `N`, `ZA0` e `ZA1`.

## Quadro completo capturado (`Z32` + `C`)
```text
?+00002772m0840050+0362609d+00002756t20+00+30111<03><CR><LF>
```
- `?`: marcador de registro com distância (`<` indica registro curto só angular, com `+****`).
- `+00002772m`: distância inclinada `SD` em mm (`2,772 m`).
- `0840050`: ângulo zenital/vertical `V` (`084° 00' 50"`).
- `+0362609d`: ângulo horizontal `Hz` (`036° 26' 09"`).
- `+00002756t`: distância horizontal `HD` em mm (`2,756 m`).
- `20+00+30`: temperatura (`20 °C`), constante de prisma (`+00 mm`) e `PPM` (`+30`).
- `111`: `BCC` (`XOR` de `?` até `+30`).

## Decisão de orientação angular
- Zerar (`0SET`), fixar (`HOLD`) e impor horizontal (`HSET`) atuam por deslocamento em software sobre o encoder absoluto.
- A coletora trata a orientação por `offsetHz` na estação ocupada, sem depender de comandos físicos na GD5.
