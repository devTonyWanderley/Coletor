// =============================================================================
// Arquivo:      gd5_coleta.cpp (C:\DEV\Coletor\PROTOCOLO\gd5_coleta.cpp)
// =============================================================================
#include "PROTOCOLO/gd5_coleta.hpp"

#include <charconv>
#include <cstdio>

namespace TP
{
namespace
{
bool LerInteiro(std::string_view txt, int& saida) noexcept
{
    if (!txt.empty() && txt.front() == '+')
    {
        txt.remove_prefix(1);
    }
    const char* inicio = txt.data();
    const char* fim = inicio + txt.size();
    const auto [ptr, ec] = std::from_chars(inicio, fim, saida);
    return ec == std::errc{} && ptr == fim;
}

bool LerGggMmSs(std::string_view txt, double& grausDecimais) noexcept
{
    if (!txt.empty() && txt.front() == '+')
    {
        txt.remove_prefix(1);
    }
    if (txt.size() != 7) return false;

    int g = 0;
    int m = 0;
    int s = 0;
    if (!LerInteiro(txt.substr(0, 3), g)) return false;
    if (!LerInteiro(txt.substr(3, 2), m)) return false;
    if (!LerInteiro(txt.substr(5, 2), s)) return false;

    grausDecimais = static_cast<double>(g) +
                    static_cast<double>(m) / 60.0 +
                    static_cast<double>(s) / 3600.0;
    return true;
}
} // namespace

unsigned char Gd5Coleta::CalcularBcc(std::string_view corpo) noexcept
{
    unsigned char bcc = 0;
    for (unsigned char c : corpo) bcc ^= c;
    return bcc;
}

std::string Gd5Coleta::MontarQuadro(std::string_view corpo)
{
    const unsigned char bcc = CalcularBcc(corpo);
    char sufixo[8];
    std::snprintf(sufixo, sizeof(sufixo), "%03u\x03\r\n", static_cast<unsigned int>(bcc));

    std::string quadro(corpo);
    quadro.append(sufixo, 6);
    return quadro;
}

std::string Gd5Coleta::QuadroAck()
{
    return MontarQuadro("\x06");
}

bool Gd5Coleta::DecodificarBloco45(std::string_view bloco45, ObservacaoGd5& out) noexcept
{
    // Layout validado (45 bytes):
    // ? +00002772m 0840050 +0362609d +00002756[t|*] 20 +00 +30
    if (bloco45.size() < 45 || bloco45.front() != '?') return false;

    int sdDecMm = 0;
    int hdDecMm = 0;

    if (!LerInteiro(bloco45.substr(1, 9), sdDecMm)) return false;
    if (!LerGggMmSs(bloco45.substr(11, 7), out.zenitalGraus)) return false;
    if (!LerGggMmSs(bloco45.substr(18, 8), out.azimuteGraus)) return false;
    if (!LerInteiro(bloco45.substr(27, 9), hdDecMm)) return false;
    if (!LerInteiro(bloco45.substr(37, 2), out.tempCelsius)) return false;
    if (!LerInteiro(bloco45.substr(39, 3), out.constanteMm)) return false;
    if (!LerInteiro(bloco45.substr(42, 3), out.ppm)) return false;

    out.sdMetros = static_cast<double>(sdDecMm) / 1000.0;
    out.hdMetros = static_cast<double>(hdDecMm) / 1000.0;
    return true;
}

std::optional<ObservacaoGd5> Gd5Coleta::DecodificarLinha(std::string_view linhaBruta) noexcept
{
    const std::size_t posEtx = linhaBruta.find('\x03');
    if (posEtx == std::string_view::npos || posEtx < 4) return std::nullopt;

    const std::string_view semTerminador = linhaBruta.substr(0, posEtx);
    if (semTerminador.front() != '?') return std::nullopt;

    const std::string_view corpo = semTerminador.substr(0, semTerminador.size() - 3);
    const std::string_view bccTxt = semTerminador.substr(semTerminador.size() - 3);

    int bccRecebido = -1;
    if (!LerInteiro(bccTxt, bccRecebido)) return std::nullopt;
    if (bccRecebido != static_cast<int>(CalcularBcc(corpo))) return std::nullopt;

    ObservacaoGd5 obs;
    obs.tipo = TipoRegistroGd5::VisadaPonto;
    if (!DecodificarBloco45(corpo, obs)) return std::nullopt;

    return obs;
}
} // namespace TP
