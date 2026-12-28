// =============================================================================
// Arquivo:      ponte_gd5.hpp (C:\DEV\Coletor\PROTOCOLO\ponte_gd5.hpp)
// Camada:       Classe-ponte entre transporte serial e núcleo de obra
// Hardware:     Geodetic GD5 (main: 002-101126 | edm: 211-126 | ang: 015-024)
// Dependências: Apenas STL C++20 e COM/serial_coletor.hpp.
// =============================================================================
#pragma once
#include "COM/serial_coletor.hpp"

#include <cstdio>
#include <string>
#include <string_view>

namespace TP
{
enum class ComandoGd5
{
    DispararMedicao,     // C
    LerUltimaMedicao,    // Ea
    ConfirmarAck,        // 0x06
    ModoAnguloHV,        // Z10
    ModoAnguloHR,        // Z12
    ModoAnguloHL,        // Z13
    ModoSdTrack,         // Z31
    ModoSdRapida,        // Z32
    ModoSdRepetRapida,   // Z33
    ModoSdPrecisa,       // Z34
    ModoSdRepetPrecisa   // Z35
};


class PonteGd5
{
public:
    PonteGd5(SerialColetor& serial, std::string porta, ConfigSerial cfg)
        : m_serial(serial), m_porta(std::move(porta)), m_cfg(cfg)
    {
    }
    static constexpr std::string_view CodigoBruto(ComandoGd5 cmd) noexcept
    {
        switch (cmd)
        {
        case ComandoGd5::DispararMedicao:    return "C";
        case ComandoGd5::LerUltimaMedicao:   return "Ea";
        case ComandoGd5::ConfirmarAck:       return "\x06";
        case ComandoGd5::ModoAnguloHV:       return "Z10";
        case ComandoGd5::ModoAnguloHR:       return "Z12";
        case ComandoGd5::ModoAnguloHL:       return "Z13";
        case ComandoGd5::ModoSdTrack:        return "Z31";
        case ComandoGd5::ModoSdRapida:       return "Z32";
        case ComandoGd5::ModoSdRepetRapida:  return "Z33";
        case ComandoGd5::ModoSdPrecisa:      return "Z34";
        case ComandoGd5::ModoSdRepetPrecisa: return "Z35";
        }
        return {};
    }


    static std::string MontarQuadro(std::string_view corpo)
    {
        unsigned char bcc = 0;
        for (unsigned char c : corpo) bcc ^= c;

        char sufixo[8];
        std::snprintf(sufixo, sizeof(sufixo), "%03u\x03\r\n", static_cast<unsigned int>(bcc));

        std::string quadro(corpo);
        quadro.append(sufixo, 6);
        return quadro;
    }

    bool Enviar(ComandoGd5 cmd) const
    {
        const std::string_view corpo = CodigoBruto(cmd);
        if (corpo.empty()) return false;
        return m_serial.EnviarComando(m_porta, m_cfg, MontarQuadro(corpo));
    }

    bool EnviarExperimental(std::string_view corpo) const
    {
        if (corpo.empty()) return false;
        return m_serial.EnviarComando(m_porta, m_cfg, MontarQuadro(corpo));
    }

private:
    SerialColetor& m_serial;
    std::string m_porta;
    ConfigSerial m_cfg;
};
} // namespace TP
