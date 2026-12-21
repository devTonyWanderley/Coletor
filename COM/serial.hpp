// =============================================================================
// Arquivo:      serial.hpp (C:\DEV\Coletor\COM\serial.hpp)
// Camada:       Aquisição de Hardware (Agnóstica de Plataforma)
// Linhagem:     top -> Serial -> Coletora (extensão aditiva para sessão contínua)
// Responsável:  Define os parâmetros de linha serial (ConfigSerial) e o
//               contrato para descoberta, transferência em lote e sessão contínua.
// Dependências: Nenhuma do projeto (apenas STL C++).
// =============================================================================
#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace TP
{
//--Structs--
// 1. Parâmetros Elétricos e de Protocolo
// Preenchidos pela janela gráfica (JanelaPrincipal) e consumidos pelo driver do SO.
struct ConfigSerial
{
    unsigned long baudRate = 9600;
    unsigned char byteSize = 8;
    unsigned char parity = 0;               // 0 = None, 1 = Odd, 2 = Even
    unsigned char stopBits = 0;             // 0 = 1 bit, 1 = 1.5 bits, 2 = 2 bits
    char fimTransmissao = '\x04';           // EOT (ou '\x1A' para SUB; '\0' = só timeout)
    unsigned long esperaInicialMs = 30000;  // Tempo máximo aguardando o 1º byte após clicar em "Iniciar"
    unsigned long timeoutSilencioMs = 1500; // Tempo sem novos bytes para considerar o envio encerrado
};

// 2. Diagnóstico de Porta Física/Virtual
struct InfoPorta
{
    std::string nome;
    bool livre = false;
};

// Callback acionado a cada bloco bruto recebido durante uma sessão contínua.
using CallbackRecepcao = std::function<void(std::string_view blocoBruto)>;

//--Classes--
// 3. Controlador Serial (Implementado por arquivo específico de SO: serial_win.cpp, etc.)
class Serial
{
public:
    // Contrato compatível com top e Serial (transferência em lote)
    static std::vector<InfoPorta> ListarPortas();
    static bool EscutarLivres(const ConfigSerial& cfg, std::vector<char>& bufferSaida);
    static bool Enviar(const std::string& nomePorta, const ConfigSerial& cfg, std::string_view dados);
    static bool EnviarParaLivres(const ConfigSerial& cfg, std::string_view dados);

    // Extensão para Coletora (porta aberta continuamente entre visadas)
    static bool EscutarContinuo(const std::string& nomePorta,
                                const ConfigSerial& cfg,
                                const std::atomic<bool>& parar,
                                CallbackRecepcao aoReceber);

    // Envio de comando curto (ex.: disparo de medição) reaproveitando a sessão
    static bool EnviarComando(const std::string& nomePorta,
                              const ConfigSerial& cfg,
                              std::string_view comando);
};
} // namespace TP
