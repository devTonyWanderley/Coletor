// =============================================================================
// Arquivo:      porta_serial.hpp (COM/porta_serial.hpp)
// Camada:       Aquisição de Hardware (Base RAII Agnóstica de Plataforma)
// Linhagem:     Fatoração Etapa 3 (PortaSerial -> SerialColetor / SerialLote)
// =============================================================================
#pragma once
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace TP
{
struct ConfigSerial
{
    unsigned long baudRate = 9600;
    unsigned char byteSize = 8;
    unsigned char parity = 0;               // 0 = None, 1 = Odd, 2 = Even
    unsigned char stopBits = 0;             // 0 = 1 bit, 1 = 1.5 bits, 2 = 2 bits
    char fimTransmissao = '\x04';           // EOT (ou '\x1A' para SUB; '\0' = só timeout)
    unsigned long esperaInicialMs = 30000;  // Tempo máximo aguardando o 1º byte
    unsigned long timeoutSilencioMs = 1500; // Tempo sem novos bytes para considerar encerrado
};

struct InfoPorta
{
    std::string nome;
    bool livre = false;
};

class PortaSerial
{
public:
    PortaSerial();
    ~PortaSerial();

    PortaSerial(const PortaSerial&) = delete;
    PortaSerial& operator=(const PortaSerial&) = delete;
    PortaSerial(PortaSerial&&) noexcept;
    PortaSerial& operator=(PortaSerial&&) noexcept;

    static std::vector<InfoPorta> ListarPortas();

    bool Abrir(const std::string& nomePorta, const ConfigSerial& cfg);
    void Fechar() noexcept;
    bool EstaAberta() const noexcept;

    // Lê até `destino.size()` bytes dentro de `timeoutMs`.
    // Retorna: > 0 (bytes lidos), 0 (timeout sem dados), -1 (erro / cabo desconectado).
    int Ler(std::span<char> destino, unsigned long timeoutMs);

    // Escreve todos os bytes de `dados` dentro de `timeoutMs`.
    bool Escrever(std::string_view dados, unsigned long timeoutMs);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
} // namespace TP
