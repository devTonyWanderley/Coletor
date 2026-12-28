// =============================================================================
// Arquivo:      serial_coletor.hpp (COM/serial_coletor.hpp)
// Camada:       Especialista de Sessão Contínua (Uso: Coletor / Android)
// Linhagem:     Fatoração Etapa 3 (Composição sobre PortaSerial)
// =============================================================================
#pragma once
#include "COM/porta_serial.hpp"

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>

namespace TP
{
using CallbackRecepcao = std::function<void(std::string_view blocoBruto)>;

class SerialColetor
{
public:
    SerialColetor() = default;
    ~SerialColetor();

    SerialColetor(const SerialColetor&) = delete;
    SerialColetor& operator=(const SerialColetor&) = delete;

    // Mantém a porta aberta continuamente enquanto `parar` for false.
    bool EscutarContinuo(const std::string& nomePorta,
                         const ConfigSerial& cfg,
                         const std::atomic<bool>& parar,
                         CallbackRecepcao aoReceber);

    // Envia comando curto reutilizando a porta aberta (ou abre pontualmente se fechada).
    bool EnviarComando(const std::string& nomePorta,
                       const ConfigSerial& cfg,
                       std::string_view comando);

private:
    std::mutex  m_mutex;
    PortaSerial m_porta;
};
} // namespace TP
