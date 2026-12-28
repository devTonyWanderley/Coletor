// =============================================================================
// Arquivo:      ponte.cpp (NUCLEO/ponte.cpp)
// Camada:       Contrato de Entrada/Saída (100% Agnóstico de Hardware)
// Dependências: NUCLEO/ponte.hpp, PROTOCOLO/leica.hpp, PROTOCOLO/geodetic.hpp
// =============================================================================
#include "NUCLEO/ponte.hpp"
#include "PROTOCOLO/geodetic.hpp"
#include "PROTOCOLO/leica.hpp"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace TP
{
std::string_view Ponte::Trim(std::string_view s) noexcept
{
    while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
    while (!s.empty() && s.back() == ' ')  s.remove_suffix(1);
    return s;
}

double Ponte::ParaDouble(std::string_view s) noexcept
{
    s = Trim(s);
    double val = std::numeric_limits<double>::quiet_NaN();

    char buf[64];
    const size_t n = (s.size() < sizeof(buf) - 1) ? s.size() : (sizeof(buf) - 1);
    std::memcpy(buf, s.data(), n);
    buf[n] = '\0';
    char* fim = nullptr;
    const double parsed = std::strtod(buf, &fim);
    if (fim != buf) val = parsed;

    return val;
}

int Ponte::ParaInt(std::string_view s) noexcept
{
    s = Trim(s);
    if (!s.empty() && s.front() == '+') s.remove_prefix(1);
    int val = -1;
    std::from_chars(s.data(), s.data() + s.size(), val);
    return val;
}

std::vector<char> Ponte::CarregaBuf(const std::filesystem::path& caminho)
{
    std::vector<char> r = {};
    std::ifstream arq(caminho, std::ios::in | std::ios::binary | std::ios::ate);
    if (!arq.is_open()) return r;
    const std::streamsize tam = arq.tellg();
    if (tam <= 0) return r;
    r.resize(static_cast<size_t>(tam));
    arq.seekg(0, std::ios::beg);
    if (!arq.read(r.data(), tam)) r.clear();
    return r;
}

std::unique_ptr<Ponte> Ponte::CriarMotor(TipoMotor tipo)
{
    switch (tipo)
    {
    case TipoMotor::LeicaDxf:
        return std::make_unique<Leica>();

    case TipoMotor::GeodeticGD5:
        return std::make_unique<GD5>();

    default:
        return nullptr;
    }
}

bool Ponte::ImportaArquivo(const std::filesystem::path& caminho, Topografia& destino)
{
    std::vector<char> buffer = CarregaBuf(caminho);
    if (buffer.empty()) return false;
    return TraduzBuffer(buffer, destino);
}

namespace
{
std::string_view ProxColuna(std::string_view& linha) noexcept
{
    size_t pos = linha.find_first_of(",;\t");
    if (pos == std::string_view::npos)
    {
        std::string_view col = linha;
        linha = {};
        return col;
    }
    std::string_view col = linha.substr(0, pos);
    linha.remove_prefix(pos + 1);
    return col;
}
} // namespace

bool Ponte::ImportaCsv(const std::filesystem::path& caminho, Topografia& destino)
{
    std::vector<char> buf = CarregaBuf(caminho);
    if (buf.empty()) return false;

    std::string_view sv(buf.data(), buf.size());

    if (sv.size() >= 3 &&
        static_cast<unsigned char>(sv[0]) == 0xEF &&
        static_cast<unsigned char>(sv[1]) == 0xBB &&
        static_cast<unsigned char>(sv[2]) == 0xBF)
    {
        sv.remove_prefix(3);
    }

    while (!sv.empty())
    {
        size_t fimLinha = sv.find('\n');
        std::string_view linha = (fimLinha == std::string_view::npos)
                                     ? sv
                                     : sv.substr(0, fimLinha);

        if (fimLinha == std::string_view::npos) sv = {};
        else sv.remove_prefix(fimLinha + 1);

        linha = Trim(linha);
        if (linha.empty()) continue;

        std::string_view colNome = Trim(ProxColuna(linha));
        std::string_view colAbci = Trim(ProxColuna(linha));
        std::string_view colOrde = Trim(ProxColuna(linha));
        std::string_view colCota = Trim(ProxColuna(linha));
        std::string_view colAtri = Trim(ProxColuna(linha));

        if (colNome.empty() || colAbci.empty() || colOrde.empty()) continue;

        double x = ParaDouble(colAbci);
        double y = ParaDouble(colOrde);

        if (std::isnan(x) || std::isnan(y)) continue;

        double z = colCota.empty() ? std::numeric_limits<double>::quiet_NaN() : ParaDouble(colCota);

        std::string strNome(colNome);
        std::string strAtri(colAtri);

        destino.Pontos.emplace_back(
            strNome.c_str(),
            strAtri.empty() ? nullptr : strAtri.c_str(),
            x, y, z
            );
    }

    return !destino.Pontos.empty();
}
} // namespace TP
