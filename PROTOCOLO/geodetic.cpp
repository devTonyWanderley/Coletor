// =============================================================================
// Arquivo:      geodetic.cpp (PROTOCOLO/geodetic.cpp)
// Camada:       Protocolo (Compartilhado entre top, Serial e Coletor)
// Responsável:  Peculiaridades do equipamento Geodetic GD5 / South NTS.
// Dependências: geodetic.hpp, gd5_coleta.hpp e STL C++20.
// =============================================================================
#include "PROTOCOLO/geodetic.hpp"
#include "PROTOCOLO/gd5_coleta.hpp"

#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <system_error>

namespace TP
{
bool GD5::TraduzBuffer(std::vector<char>& buffer, Topografia& destino)
{
    LimpaReceiver(buffer);
    if (buffer.empty()) return false;

    std::string_view sv(buffer.data(), buffer.size());
    size_t pos = 0;
    std::string_view reg;

    Ponto estAtual("0", "EST", 0.0, 0.0, 0.0);
    double hi = 0.0;
    bool primeiraEstacao = true;

    while (ProxRegistro(sv, pos, reg))
    {
        ObservacaoGd5 obs = AnalisaRegistro(reg);

        if (obs.tipo == TipoRegistroGd5::Estacao)
        {
            hi = obs.altSinal;
            std::string strNome(obs.nome);

            if (primeiraEstacao)
            {
                estAtual = Ponto(strNome.c_str(), "EST", 0.0, 0.0, 0.0);
                destino.Pontos.push_back(estAtual);
                primeiraEstacao = false;
            }
            else
            {
                const Ponto* pAnterior = BuscaPonto(destino, obs.nome);
                if (pAnterior)
                {
                    estAtual = *pAnterior;
                }
                else
                {
                    estAtual = Ponto(strNome.c_str(), "EST", estAtual.Abci, estAtual.Orde, estAtual.Cota);
                }
            }
        }
        else if (obs.tipo == TipoRegistroGd5::VisadaPonto)
        {
            double azRad  = GrausPraRad(obs.azimuteGraus);
            double zenRad = GrausPraRad(obs.zenitalGraus);

            double dE = obs.hdMetros * std::sin(azRad);
            double dN = obs.hdMetros * std::cos(azRad);
            double dH = (obs.hdMetros / std::tan(zenRad)) + hi - obs.altSinal;

            std::string strNome(obs.nome);
            std::string strAtri(obs.atri);

            destino.Pontos.emplace_back(
                strNome.c_str(),
                strAtri.empty() ? nullptr : strAtri.c_str(),
                estAtual.Abci + dE,
                estAtual.Orde + dN,
                estAtual.Cota + dH
                );
        }
        else if (obs.tipo == TipoRegistroGd5::VisadaDirecao)
        {
            if (obs.nome == "NORTE") continue;

            double azRad = GrausPraRad(obs.azimuteGraus);
            std::string strNome(obs.nome);
            std::string strAtri(obs.atri);

            Ponto diretor(nullptr, nullptr, std::sin(azRad), std::cos(azRad), 0.0);
            destino.SemiRetas.emplace_back(
                strNome.c_str(),
                strAtri.empty() ? nullptr : strAtri.c_str(),
                estAtual,
                diretor
                );
        }
    }

    return !destino.Pontos.empty();
}
void GD5::LimpaReceiver(std::vector<char>& buf)
{
    size_t in = 0;
    for (size_t get = 0; get < buf.size(); get++)
    {
        char c = buf[get];
        if (c == '\x03')
        {
            if (in >= 4) in -= 4;
            continue;
        }
        if (static_cast<unsigned char>(c) < ' ') continue;
        buf[in++] = c;
    }
    while (in > 0 && buf[in - 1] == ' ') --in;
    buf.resize(in);
}

bool GD5::ProxRegistro(std::string_view sv, size_t& pos, std::string_view& reg)
{
    if (pos >= sv.size()) return false;

    while (pos + 1 < sv.size())
    {
        if (sv[pos] == '_' && (sv[pos + 1] == '\'' || sv[pos + 1] == '+')) break;
        ++pos;
    }
    if (pos + 1 >= sv.size()) return false;

    size_t prox = pos + 2;
    while (prox + 1 < sv.size())
    {
        if (sv[prox] == '_' && (sv[prox + 1] == '\'' || sv[prox + 1] == '+')) break;
        ++prox;
    }
    if (prox + 1 >= sv.size()) prox = sv.size();

    reg = Trim(sv.substr(pos, prox - pos));
    pos = prox;
    return !reg.empty();
}

double GD5::DmsParaGraus(std::string_view dms) noexcept
{
    dms = Trim(dms);
    if (dms.empty()) return std::numeric_limits<double>::quiet_NaN();

    double sinal = 1.0;
    if (dms.front() == '-')
    {
        sinal = -1.0;
        dms.remove_prefix(1);
    }
    else if (dms.front() == '+')
    {
        dms.remove_prefix(1);
    }

    if (dms.size() < 7) return std::numeric_limits<double>::quiet_NaN();

    int graus = ParaInt(dms.substr(0, 3));
    int mins  = ParaInt(dms.substr(3, 2));
    int segs  = ParaInt(dms.substr(5, 2));
    if (graus < 0 || mins < 0 || segs < 0) return std::numeric_limits<double>::quiet_NaN();

    return sinal * (graus + (mins / 60.0) + (segs / 3600.0));
}
ObservacaoGd5 GD5::AnalisaRegistro(std::string_view reg)
{
    ObservacaoGd5 item;
    if (reg.size() < 3) return item;

    // 1. CASO ESTAÇÃO: _'0_(P_)1.676
    if (reg[1] == '\'')
    {
        item.tipo = TipoRegistroGd5::Estacao;
        size_t fimNome = reg.find('_', 2);
        if (fimNome != std::string_view::npos)
        {
            item.nome = Trim(reg.substr(2, fimNome - 2));
        }

        size_t posFecha = reg.find(')', fimNome);
        if (posFecha != std::string_view::npos)
        {
            item.altSinal = ParaDouble(reg.substr(posFecha + 1));
        }
        return item;
    }

    // 2. CASO VISADA (_+...)
    if (reg[1] == '+')
    {
        size_t fimNome = reg.find('_', 2);
        if (fimNome == std::string_view::npos) return item;
        item.nome = Trim(reg.substr(2, fimNome - 2));

        size_t posAtri = reg.find("_*", fimNome);
        if (posAtri != std::string_view::npos)
        {
            size_t fimAtri = reg.find('_', posAtri + 2);
            if (fimAtri != std::string_view::npos)
            {
                item.atri = Trim(reg.substr(posAtri + 2, fimAtri - (posAtri + 2)));
            }
        }

        size_t posAlt = reg.find("_,", fimNome);
        if (posAlt != std::string_view::npos)
        {
            size_t fimAlt = reg.find('_', posAlt + 2);
            if (fimAlt == std::string_view::npos) fimAlt = reg.size();
            item.altSinal = ParaDouble(reg.substr(posAlt + 2, fimAlt - (posAlt + 2)));
        }

        size_t posMenor = reg.find('<', fimNome);
        size_t posInter = reg.find('?', fimNome);

        if (posMenor != std::string_view::npos && (posInter == std::string_view::npos || posMenor < posInter))
        {
            // Visada Direção: <0811413+1194753+****...
            item.tipo = TipoRegistroGd5::VisadaDirecao;
            if (posMenor + 16 <= reg.size())
            {
                item.zenitalGraus = DmsParaGraus(reg.substr(posMenor + 1, 7));
                item.azimuteGraus = DmsParaGraus(reg.substr(posMenor + 8, 8));
            }
        }
        else if (posInter != std::string_view::npos)
        {
            // Visada Completa: ?+00023023m0811410+1194753d+00022754*20+00+30
            item.tipo = TipoRegistroGd5::VisadaPonto;

            // Tenta decodificar o bloco completo de 45 bytes (inclui sdMetros e telemetria)
            if (!Gd5Coleta::DecodificarBloco45(reg.substr(posInter), item))
            {
                // Fallback seguro caso o registro no .raw venha truncado sem telemetria
                size_t posM = reg.find('m', posInter);
                if (posM != std::string_view::npos && posM + 16 <= reg.size())
                {
                    item.zenitalGraus = DmsParaGraus(reg.substr(posM + 1, 7));
                    item.azimuteGraus = DmsParaGraus(reg.substr(posM + 8, 8));
                }
                size_t posD = reg.find('d', posM);
                if (posD != std::string_view::npos)
                {
                    size_t fimDh = reg.find('*', posD);
                    if (fimDh == std::string_view::npos) fimDh = reg.size();
                    int dhDecMm = ParaInt(reg.substr(posD + 1, fimDh - (posD + 1)));
                    if (dhDecMm >= 0) item.hdMetros = dhDecMm / 1000.0;
                }
            }
        }
    }
    return item;
}

const Ponto* GD5::BuscaPonto(const Topografia& topo, std::string_view nome) const
{
    if (nome.empty()) return nullptr;
    for (size_t i = topo.Pontos.size(); i > 0; --i)
    {
        const Ponto& p = topo.Pontos[i - 1];
        if (p.Nome && nome == p.Nome)
        {
            return &p;
        }
    }
    return nullptr;
}
void EscreveCoordGD5(char* ptr, double metros) noexcept
{
    if (std::isnan(metros)) metros = 0.0;

    char sinal = (metros < 0.0) ? '-' : '+';
    long long decMm = std::llround(std::abs(metros) * 10000.0);

    *ptr++ = sinal;
    std::memset(ptr, '0', 9);

    char tmp[24];
    auto [p, ec] = std::to_chars(tmp, tmp + sizeof(tmp), decMm);
    if (ec == std::errc())
    {
        size_t len = static_cast<size_t>(p - tmp);
        if (len > 9) len = 9;
        std::memcpy(ptr + (9 - len), tmp, len);
    }
}

void EscreveBCC(std::string_view dados, char out[3]) noexcept
{
    uint8_t x = 0;
    for (unsigned char c : dados)
    {
        x ^= c;
    }

    out[0] = '0' + (x / 100);
    out[1] = '0' + ((x / 10) % 10);
    out[2] = '0' + (x % 10);
}

std::string GD5::GerarBufferEnvio(const Topografia& origem) const
{
    if (origem.Pontos.empty()) return {};

    std::string saida;
    saida.reserve(origem.Pontos.size() * 80);

    char linha[256];

    for (const auto& p : origem.Pontos)
    {
        if (!p.Nome) continue;

        char* ptr = linha;

        *ptr++ = ' ';
        *ptr++ = '_';
        *ptr++ = '+';

        std::memset(ptr, ' ', 10);
        std::string_view nome(p.Nome);
        size_t tamNome = (nome.size() > 10) ? 10 : nome.size();
        std::memcpy(ptr, nome.data(), tamNome);
        ptr += 10;
        *ptr++ = '_';

        *ptr++ = ' ';
        *ptr++ = 'x';
        EscreveCoordGD5(ptr, p.Abci);
        ptr += 10;
        *ptr++ = '_';

        *ptr++ = ' ';
        *ptr++ = 'y';
        EscreveCoordGD5(ptr, p.Orde);
        ptr += 10;
        *ptr++ = '_';

        *ptr++ = ' ';
        *ptr++ = 'z';
        EscreveCoordGD5(ptr, p.Cota);
        ptr += 10;
        *ptr++ = '_';

        if (p.Atri && p.Atri[0] != '\0')
        {
            std::string_view atri(p.Atri);
            if (atri.size() > 16) atri = atri.substr(0, 16);
            *ptr++ = '_';
            *ptr++ = '*';
            std::memcpy(ptr, atri.data(), atri.size());
            ptr += atri.size();
            *ptr++ = '_';
        }

        std::string_view payload(linha, static_cast<size_t>(ptr - linha));
        char bcc[3];
        EscreveBCC(payload, bcc);

        saida.push_back('\x02');
        saida.append(payload);
        saida.append(bcc, 3);
        saida.push_back('\x03');
        saida.append("\r\n");
    }

    saida.push_back('\x04');
    saida.append("\r\n");

    return saida;
}
} // namespace TP
