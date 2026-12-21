# Linhagem do Projeto Coletor

## Papel no ecossistema (`C:\DEV\`)
- `top`: escritório (desktop) — descarga, filtro, DXF e MDT.
- `Serial`: ponte enxuta — envio e recebimento de arquivos em lote com a estação.
- `Coletor`: operação em campo (Android) — a obra vive na memória do celular/tablet e a estação atua como sensor.

## Evolução do motor serial (`Com/`)
1. Origem em `C:\DEV\top` (primeira versão).
2. Aprimoramento em `C:\DEV\Serial` (Windows Win32 e Android USB Host).
3. Expansão em `C:\DEV\Coletor` (escuta contínua em campo e futura troca de meio físico para Bluetooth/rádio).

## Regra de compatibilidade
- Preservar o fluxo de envio/recebimento em lote usado por `top` e `Serial`.
- Isolar o transporte físico (cabo USB-Serial hoje; Bluetooth/rádio depois) da leitura de quadros e da caderneta da obra.
