// =============================================================================
// Arquivo:      serial_android.cpp (C:\DEV\Coletor\COM\serial_win.cpp)
// Camada:       Aquisição de Hardware
// Responsável:  Descobre adaptadores USB-Serial conectados na porta e
//               lê o fluxo de bytes brutos respeitando ConfigSerial.
// =============================================================================

#include "serial.hpp"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mutex>

namespace TP
{
namespace
{
std::mutex g_mutexSessao;
HANDLE     g_portaSessao = INVALID_HANDLE_VALUE;
} // namespace

static bool ConfiguraPorta(HANDLE h, const ConfigSerial& cfg)
{
    PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    DCB dcb = {};
    dcb.DCBlength = sizeof(DCB);
    if (!GetCommState(h, &dcb)) return false;
    dcb.BaudRate = cfg.baudRate;
    dcb.ByteSize = cfg.byteSize;
    dcb.Parity   = cfg.parity;
    dcb.StopBits = cfg.stopBits;
    dcb.fBinary  = TRUE;
    dcb.fParity  = (cfg.parity != NOPARITY) ? TRUE : FALSE;
    return SetCommState(h, &dcb) != FALSE;
}

std::vector<InfoPorta> Serial::ListarPortas()
{
    std::vector<InfoPorta> lista;
    HKEY hKey;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &hKey) != ERROR_SUCCESS)return lista;
    constexpr DWORD TAM_BUF = 256;
    char nomeValor[TAM_BUF];
    char dadoPorta[TAM_BUF];
    DWORD index = 0;
    while (true)
    {
        DWORD tamNome = TAM_BUF;
        DWORD tamDado = TAM_BUF;
        DWORD tipo = 0;
        LONG res = RegEnumValueA(hKey, index++, nomeValor, &tamNome, nullptr, &tipo, reinterpret_cast<LPBYTE>(dadoPorta), &tamDado);
        if (res != ERROR_SUCCESS) break;
        if (tipo == REG_SZ)
        {
            InfoPorta info;
            info.nome = dadoPorta;
            std::string caminho = "\\\\.\\" + info.nome;
            HANDLE h = CreateFileA(caminho.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h != INVALID_HANDLE_VALUE)
            {
                info.livre = true;
                CloseHandle(h);
            }
            else info.livre = false;
            lista.push_back(info);
        }
    }
    RegCloseKey(hKey);
    return lista;
}

bool Serial::EscutarLivres(const ConfigSerial& cfg, std::vector<char>& bufferSaida)
{
    bufferSaida.clear();
    // 1. Descobre e abre todas as portas livres simultaneamente
    std::vector<InfoPorta> portas = ListarPortas();
    std::vector<HANDLE> handles;
    COMMTIMEOUTS toPoll = {};
    toPoll.ReadIntervalTimeout        = MAXDWORD;
    toPoll.ReadTotalTimeoutMultiplier = MAXDWORD;
    toPoll.ReadTotalTimeoutConstant   = 10; // 10ms por porta na varredura
    for (const auto& p : portas)
    {
        if (!p.livre) continue;
        std::string caminho = "\\\\.\\" + p.nome;
        HANDLE h = CreateFileA(caminho.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE)
        {
            if (ConfiguraPorta(h, cfg))
            {
                SetCommTimeouts(h, &toPoll);
                handles.push_back(h);
            }
            else CloseHandle(h);
        }
    }
    if (handles.empty()) return false;
    // 2. Varre todas as portas abertas até que a primeira receba dados
    HANDLE portaAtiva = INVALID_HANDLE_VALUE;
    constexpr DWORD TAM_BLOCO = 256;
    char bloco[TAM_BLOCO];
    DWORD lidos = 0;
    ULONGLONG inicioEspera = GetTickCount64();
    while (portaAtiva == INVALID_HANDLE_VALUE)
    {
        if (GetTickCount64() - inicioEspera > cfg.esperaInicialMs)break; // Estourou o tempo máximo de espera inicial
        for (size_t i = 0; i < handles.size(); ++i)
        {
            if (ReadFile(handles[i], bloco, TAM_BLOCO, &lidos, nullptr) && lidos > 0)
            {
                portaAtiva = handles[i];
                for (DWORD k = 0; k < lidos; ++k) bufferSaida.push_back(bloco[k]);
                break;
            }
        }
        if (portaAtiva == INVALID_HANDLE_VALUE) Sleep(15); // Evita consumo de 100% de CPU enquanto aguarda o disparo da estação
    }
    // 3. Fecha imediatamente todas as outras portas ociosas
    for (HANDLE h : handles) if (h != portaAtiva) CloseHandle(h);
    if (portaAtiva == INVALID_HANDLE_VALUE) return false;
    // 4. Trava exclusivamente na porta ativa até o fim da transmissão
    COMMTIMEOUTS toLeitura = {};
    toLeitura.ReadIntervalTimeout        = cfg.timeoutSilencioMs;
    toLeitura.ReadTotalTimeoutMultiplier = 0;
    toLeitura.ReadTotalTimeoutConstant   = cfg.timeoutSilencioMs;
    SetCommTimeouts(portaAtiva, &toLeitura);
    bool encerrou = false;
    // Verifica se o sinal de fim já veio no primeiro bloco capturado
    if (cfg.fimTransmissao != '\0')
    {
        for (char c : bufferSaida)
        {
            if (c == cfg.fimTransmissao)
            {
                encerrou = true;
                break;
            }
        }
    }
    while (!encerrou && ReadFile(portaAtiva, bloco, TAM_BLOCO, &lidos, nullptr) && lidos > 0)
    {
        for (DWORD i = 0; i < lidos; ++i)
        {
            bufferSaida.push_back(bloco[i]);
            if (cfg.fimTransmissao != '\0' && bloco[i] == cfg.fimTransmissao)
            {
                encerrou = true;
                break;
            }
        }
    }
    CloseHandle(portaAtiva);
    return !bufferSaida.empty();
}
bool Serial::Enviar(const std::string& nomePorta, const ConfigSerial& cfg, std::string_view dados)
{
    if (nomePorta.empty() || dados.empty()) return false;

    std::string caminho = "\\\\.\\" + nomePorta;
    HANDLE h = CreateFileA(caminho.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    if (!ConfiguraPorta(h, cfg))
    {
        CloseHandle(h);
        return false;
    }

    COMMTIMEOUTS toEscrita = {};
    toEscrita.WriteTotalTimeoutMultiplier = 10;
    toEscrita.WriteTotalTimeoutConstant   = 2000;
    SetCommTimeouts(h, &toEscrita);

    const char* ptr = dados.data();
    size_t restante = dados.size();
    bool sucesso = true;

    while (restante > 0)
    {
        DWORD bloco = (restante > 4096) ? 4096 : static_cast<DWORD>(restante);
        DWORD escritos = 0;

        if (!WriteFile(h, ptr, bloco, &escritos, nullptr) || escritos == 0)
        {
            sucesso = false;
            break;
        }

        ptr += escritos;
        restante -= escritos;
    }

    if (sucesso)
    {
        FlushFileBuffers(h); // Garante que o driver USB-Serial despachou todos os bytes fisicamente antes de fechar
    }

    CloseHandle(h);
    return sucesso;
}

bool Serial::EnviarParaLivres(const ConfigSerial& cfg, std::string_view dados)
{
    if (dados.empty()) return false;

    std::vector<InfoPorta> portas = ListarPortas();
    bool enviouAlguma = false;

    for (const auto& p : portas)
    {
        if (!p.livre) continue;
        if (Enviar(p.nome, cfg, dados))
        {
            enviouAlguma = true;
        }
    }

    return enviouAlguma;
}

bool Serial::EscutarContinuo(const std::string& nomePorta,
                             const ConfigSerial& cfg,
                             const std::atomic<bool>& parar,
                             CallbackRecepcao aoReceber)
{
    if (nomePorta.empty()) return false;

    const std::string caminho = "\\\\.\\" + nomePorta;
    HANDLE h = CreateFileA(caminho.c_str(),
                           GENERIC_READ | GENERIC_WRITE,
                           0,
                           nullptr,
                           OPEN_EXISTING,
                           0,
                           nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    if (!ConfiguraPorta(h, cfg))
    {
        CloseHandle(h);
        return false;
    }

    // Timeout curto (50 ms) para reagir rápido ao sinal `parar` sem travar CPU
    COMMTIMEOUTS to = {};
    to.ReadIntervalTimeout        = MAXDWORD;
    to.ReadTotalTimeoutMultiplier = MAXDWORD;
    to.ReadTotalTimeoutConstant   = 50;
    to.WriteTotalTimeoutMultiplier = 10;
    to.WriteTotalTimeoutConstant   = 2000;
    SetCommTimeouts(h, &to);

    {
        std::lock_guard<std::mutex> lock(g_mutexSessao);
        g_portaSessao = h;
    }

    constexpr DWORD TAM_BLOCO = 256;
    char bloco[TAM_BLOCO];
    DWORD lidos = 0;

    while (!parar.load(std::memory_order_relaxed))
    {
        lidos = 0;
        if (ReadFile(h, bloco, TAM_BLOCO, &lidos, nullptr) && lidos > 0)
        {
            if (aoReceber)
            {
                aoReceber(std::string_view(bloco, lidos));
            }
        }
        else if (GetLastError() != ERROR_SUCCESS && GetLastError() != ERROR_TIMEOUT)
        {
            // Cabo desconectado ou adaptador USB-Serial removido
            break;
        }
    }

    {
        std::lock_guard<std::mutex> lock(g_mutexSessao);
        if (g_portaSessao == h) g_portaSessao = INVALID_HANDLE_VALUE;
    }

    CloseHandle(h);
    return true;
}

bool Serial::EnviarComando(const std::string& nomePorta,
                           const ConfigSerial& cfg,
                           std::string_view comando)
{
    if (comando.empty()) return false;

    {
        std::lock_guard<std::mutex> lock(g_mutexSessao);
        if (g_portaSessao != INVALID_HANDLE_VALUE)
        {
            DWORD escritos = 0;
            const BOOL ok = WriteFile(g_portaSessao,
                                      comando.data(),
                                      static_cast<DWORD>(comando.size()),
                                      &escritos,
                                      nullptr);
            if (ok && escritos == comando.size())
            {
                FlushFileBuffers(g_portaSessao);
                return true;
            }
            return false;
        }
    }

    // Sem sessão contínua ativa: cai no envio pontual já existente
    return Enviar(nomePorta, cfg, comando);
}

} // namespace TP
