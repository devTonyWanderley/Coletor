// =============================================================================
// Arquivo:      serial_coletor.cpp (COM/serial_coletor.cpp)
// Camada:       Especialista de Sessão Contínua (Uso: Coletor / Android)
// Linhagem:     Fatoração Etapa 3 (Composição sobre PortaSerial)
// =============================================================================
#include "COM/serial_coletor.hpp"

#include <array>

namespace TP
{
SerialColetor::~SerialColetor()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_porta.Fechar();
}

bool SerialColetor::EscutarContinuo(const std::string& nomePorta,
                                    const ConfigSerial& cfg,
                                    const std::atomic<bool>& parar,
                                    CallbackRecepcao aoReceber)
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_porta.Abrir(nomePorta, cfg))
        {
            return false;
        }
    }

    std::array<char, 256> bloco{};

    while (!parar.load(std::memory_order_relaxed))
    {
        int lidos = 0;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (!m_porta.EstaAberta())
            {
                break;
            }
            lidos = m_porta.Ler(bloco, 50);
        }

        if (lidos > 0)
        {
            if (aoReceber)
            {
                aoReceber(std::string_view(bloco.data(), static_cast<std::size_t>(lidos)));
            }
        }
        else if (lidos < 0)
        {
            // Cabo desconectado ou erro de hardware
            break;
        }
    }

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_porta.Fechar();
    }

    return true;
}

bool SerialColetor::EnviarComando(const std::string& nomePorta,
                                  const ConfigSerial& cfg,
                                  std::string_view comando)
{
    if (comando.empty())
    {
        return false;
    }

    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_porta.EstaAberta())
    {
        return m_porta.Escrever(comando, 1000);
    }

    // Sem sessão contínua ativa: abre pontualmente, envia e fecha via RAII
    PortaSerial portaPontual;
    if (!portaPontual.Abrir(nomePorta, cfg))
    {
        return false;
    }

    return portaPontual.Escrever(comando, 2000);
}
} // namespace TP
