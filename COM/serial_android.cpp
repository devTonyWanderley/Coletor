// =============================================================================
// Arquivo:      serial_android.cpp (COM/serial_android.cpp)
// Camada:       Aquisição de Hardware (Android USB Host / OTG via JNI)
// Linhagem:     Unificação Serial + Coletora (lote + sessão contínua + controlTransfer)
// =============================================================================
#include "COM/serial.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJniEnvironment>
#include <QJniObject>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace TP {
namespace
{
struct SessaoUsbAndroid
{
    QJniObject conexao;
    QJniObject usbInterface;
    QJniObject endpointIn;
    QJniObject endpointOut;
    int vid = 0;
    bool ativa = false;
};

std::mutex       g_mutexSessao;
SessaoUsbAndroid g_sessao;

std::string NomeChipset(int vid, int pid)
{
    switch (vid)
    {
    case 0x0403: return "FTDI (VID:0403 PID:" + std::to_string(pid) + ")";
    case 0x1A86: return "CH340 (VID:1A86 PID:" + std::to_string(pid) + ")";
    case 0x067B: return "Prolific PL2303 (VID:067B PID:" + std::to_string(pid) + ")";
    case 0x10C4: return "Silicon Labs CP210x (VID:10C4 PID:" + std::to_string(pid) + ")";
    default:     return "USB-Serial (VID:" + std::to_string(vid) + ")";
    }
}

void ConfigurarLinhaUsb(QJniObject& conexao, int vid, const ConfigSerial& cfg)
{
    if (vid == 0x0403) // FTDI (FT232RL)
    {
        conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                 0x40, 0x00, 0, 0, nullptr, 0, 500);

        const int divisor = (cfg.baudRate > 0) ? static_cast<int>(3000000 / cfg.baudRate) : 312;
        conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                 0x40, 0x03, divisor & 0xFFFF, (divisor >> 16) & 0xFFFF, nullptr, 0, 500);

        const int dataCfg = static_cast<int>(cfg.byteSize)
                            | (static_cast<int>(cfg.parity) << 8)
                            | (static_cast<int>(cfg.stopBits) << 11);
        conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                 0x40, 0x04, dataCfg, 0, nullptr, 0, 500);
    }
    else if (vid == 0x10C4) // Silicon Labs CP210x
    {
        conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                 0x41, 0x00, 0x0001, 0, nullptr, 0, 500);

        QJniEnvironment env;
        jbyteArray baudBytes = env->NewByteArray(4);
        if (baudBytes)
        {
            jbyte raw[] = {
                static_cast<jbyte>(cfg.baudRate & 0xFF),
                static_cast<jbyte>((cfg.baudRate >> 8) & 0xFF),
                static_cast<jbyte>((cfg.baudRate >> 16) & 0xFF),
                static_cast<jbyte>((cfg.baudRate >> 24) & 0xFF)
            };
            env->SetByteArrayRegion(baudBytes, 0, 4, raw);
            conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                     0x41, 0x1E, 0, 0, baudBytes, 4, 500);
            env->DeleteLocalRef(baudBytes);
        }
    }
    else if (vid == 0x1A86) // WCH CH340 / CH341
    {
        // 1. Inicializa o chip CH340 (0xA1)
        conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                 0x40, 0xA1, 0, 0, nullptr, 0, 500);

        // 2. Configura formato de quadro (LCR: 0xC3 = RX/TX habilitados, 8 bits, 1 stop, sem paridade)
        int lcr = 0xC0; // Habilita RX e TX
        if (cfg.byteSize == 8) lcr |= 0x03;
        else if (cfg.byteSize == 7) lcr |= 0x02;
        if (cfg.stopBits == 2) lcr |= 0x04;
        if (cfg.parity == 1) lcr |= 0x08;      // Odd
        else if (cfg.parity == 2) lcr |= 0x18; // Even

        conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                 0x40, 0x9A, 0x2518, lcr, nullptr, 0, 500);

        // 3. Calcula divisor e prescaler do CH340 (Clock base 48 MHz)
        int baudReg = 0xB202; // 9600 bps padrão
        switch (cfg.baudRate)
        {
        case 2400:   baudReg = 0xD901; break;
        case 4800:   baudReg = 0x6402; break;
        case 9600:   baudReg = 0xB202; break;
        case 19200:  baudReg = 0xD902; break;
        case 38400:  baudReg = 0x6403; break;
        case 57600:  baudReg = 0x9803; break;
        case 115200: baudReg = 0xCC03; break;
        default:     baudReg = 0xB202; break;
        }
        conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                 0x40, 0x9A, 0x1312, baudReg, nullptr, 0, 500);

        // 4. Ativa sinais de controle de modem DTR e RTS (0xA4)
        conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                 0x40, 0xA4, 0xFF9F, 0, nullptr, 0, 500);
    }
}

void SolicitarPermissaoUsb(QJniObject& context, QJniObject& usbManager, QJniObject& device)
{
    const QString pkgName = context.callObjectMethod<jstring>("getPackageName").toString();
    const QJniObject action = QJniObject::fromString(pkgName + ".USB_PERMISSION");
    const QJniObject intent("android/content/Intent", "(Ljava/lang/String;)V", action.object<jstring>());

    const QJniObject pendingIntent = QJniObject::callStaticObjectMethod(
        "android/app/PendingIntent",
        "getBroadcast",
        "(Landroid/content/Context;ILandroid/content/Intent;I)Landroid/app/PendingIntent;",
        context.object<jobject>(),
        0,
        intent.object<jobject>(),
        0x04000000 /* FLAG_IMMUTABLE */);

    usbManager.callMethod<void>(
        "requestPermission",
        "(Landroid/hardware/usb/UsbDevice;Landroid/app/PendingIntent;)V",
        device.object<jobject>(),
        pendingIntent.object<jobject>());
}

QJniObject ObterUsbManager(QJniObject& outContext)
{
    outContext = QNativeInterface::QAndroidApplication::context();
    if (!outContext.isValid()) return {};

    const QJniObject servico = QJniObject::fromString("usb");
    return outContext.callObjectMethod(
        "getSystemService",
        "(Ljava/lang/String;)Ljava/lang/Object;",
        servico.object<jstring>());
}

bool AbrirSessaoUsb(const std::string& nomeAlvo, const ConfigSerial& cfg, SessaoUsbAndroid& out)
{
    QJniObject context;
    QJniObject usbManager = ObterUsbManager(context);
    if (!usbManager.isValid()) return false;

    QJniObject mapa = usbManager.callObjectMethod("getDeviceList", "()Ljava/util/HashMap;");
    if (!mapa.isValid()) return false;

    QJniObject valores = mapa.callObjectMethod("values", "()Ljava/util/Collection;");
    QJniObject iter = valores.callObjectMethod("iterator", "()Ljava/util/Iterator;");

    while (iter.callMethod<jboolean>("hasNext", "()Z"))
    {
        QJniObject device = iter.callObjectMethod("next", "()Ljava/lang/Object;");
        if (!device.isValid()) continue;

        const int vid = device.callMethod<jint>("getVendorId", "()I");
        const int pid = device.callMethod<jint>("getProductId", "()I");
        const std::string nomeDev = device.callObjectMethod<jstring>("getDeviceName").toString().toStdString();
        const std::string nomeChip = NomeChipset(vid, pid);

        if (!nomeAlvo.empty() && nomeDev != nomeAlvo && nomeChip != nomeAlvo)
        {
            continue;
        }

        const jboolean temPermissao = usbManager.callMethod<jboolean>(
            "hasPermission",
            "(Landroid/hardware/usb/UsbDevice;)Z",
            device.object<jobject>());

        if (!temPermissao)
        {
            SolicitarPermissaoUsb(context, usbManager, device);
            continue;
        }

        const jint qtdIfaces = device.callMethod<jint>("getInterfaceCount", "()I");
        for (jint i = 0; i < qtdIfaces; ++i)
        {
            QJniObject iface = device.callObjectMethod(
                "getInterface",
                "(I)Landroid/hardware/usb/UsbInterface;",
                i);
            QJniObject epIn;
            QJniObject epOut;

            const jint qtdEps = iface.callMethod<jint>("getEndpointCount", "()I");
            for (jint e = 0; e < qtdEps; ++e)
            {
                QJniObject ep = iface.callObjectMethod(
                    "getEndpoint",
                    "(I)Landroid/hardware/usb/UsbEndpoint;",
                    e);
                const jint tipo = ep.callMethod<jint>("getType", "()I");
                const jint dir  = ep.callMethod<jint>("getDirection", "()I");
                // USB_ENDPOINT_XFER_BULK = 2 | USB_DIR_IN = 0x80 | USB_DIR_OUT = 0x00
                if (tipo == 2 && dir == 0x80 && !epIn.isValid()) epIn = ep;
                if (tipo == 2 && dir == 0x00 && !epOut.isValid()) epOut = ep;
            }

            if (epIn.isValid() && epOut.isValid())
            {
                QJniObject conn = usbManager.callObjectMethod(
                    "openDevice",
                    "(Landroid/hardware/usb/UsbDevice;)Landroid/hardware/usb/UsbDeviceConnection;",
                    device.object<jobject>());
                if (!conn.isValid()) continue;

                const jboolean claimed = conn.callMethod<jboolean>(
                    "claimInterface",
                    "(Landroid/hardware/usb/UsbInterface;Z)Z",
                    iface.object<jobject>(),
                    static_cast<jboolean>(true));
                if (!claimed)
                {
                    conn.callMethod<void>("close", "()V");
                    continue;
                }

                ConfigurarLinhaUsb(conn, vid, cfg);

                out.conexao      = conn;
                out.usbInterface = iface;
                out.endpointIn   = epIn;
                out.endpointOut  = epOut;
                out.vid          = vid;
                out.ativa        = true;
                return true;
            }
        }
    }
    return false;
}

void FecharSessaoUsb(SessaoUsbAndroid& s)
{
    if (s.conexao.isValid())
    {
        if (s.usbInterface.isValid())
        {
            s.conexao.callMethod<jboolean>(
                "releaseInterface",
                "(Landroid/hardware/usb/UsbInterface;)Z",
                s.usbInterface.object<jobject>());
        }
        s.conexao.callMethod<void>("close", "()V");
    }
    s = {};
}

bool EscreverBulk(SessaoUsbAndroid& s, std::string_view dados, jint timeoutMs)
{
    if (!s.ativa || dados.empty()) return false;

    QJniEnvironment env;
    const char* ptr = dados.data();
    std::size_t restante = dados.size();

    while (restante > 0)
    {
        const jsize tamBloco = (restante > 1024) ? 1024 : static_cast<jsize>(restante);
        jbyteArray arr = env->NewByteArray(tamBloco);
        if (!arr) return false;

        env->SetByteArrayRegion(arr, 0, tamBloco, reinterpret_cast<const jbyte*>(ptr));
        const jint enviados = s.conexao.callMethod<jint>(
            "bulkTransfer",
            "(Landroid/hardware/usb/UsbEndpoint;[BII)I",
            s.endpointOut.object<jobject>(),
            arr,
            tamBloco,
            timeoutMs);
        env->DeleteLocalRef(arr);

        if (enviados <= 0) return false;

        ptr += enviados;
        restante -= static_cast<std::size_t>(enviados);
    }
    return true;
}

}

std::vector<InfoPorta> Serial::ListarPortas()
{
    std::vector<InfoPorta> lista;
    QJniObject context;
    QJniObject usbManager = ObterUsbManager(context);
    if (!usbManager.isValid()) return lista;

    QJniObject mapa = usbManager.callObjectMethod("getDeviceList", "()Ljava/util/HashMap;");
    if (!mapa.isValid()) return lista;

    QJniObject valores = mapa.callObjectMethod("values", "()Ljava/util/Collection;");
    QJniObject iter = valores.callObjectMethod("iterator", "()Ljava/util/Iterator;");

    while (iter.callMethod<jboolean>("hasNext", "()Z"))
    {
        QJniObject device = iter.callObjectMethod("next", "()Ljava/lang/Object;");
        if (!device.isValid()) continue;

        const int vid = device.callMethod<jint>("getVendorId", "()I");
        const int pid = device.callMethod<jint>("getProductId", "()I");
        const jboolean perm = usbManager.callMethod<jboolean>(
            "hasPermission",
            "(Landroid/hardware/usb/UsbDevice;)Z",
            device.object<jobject>());

        InfoPorta info;
        info.nome  = NomeChipset(vid, pid);
        info.livre = (perm == JNI_TRUE);
        lista.push_back(std::move(info));
    }
    return lista;
}
bool Serial::EscutarLivres(const ConfigSerial& cfg, std::vector<char>& bufferSaida)
{
    bufferSaida.clear();
    SessaoUsbAndroid s;
    if (!AbrirSessaoUsb("", cfg, s)) return false;

    QJniEnvironment env;
    constexpr jsize TAM_BLOCO = 512;
    jbyteArray arr = env->NewByteArray(TAM_BLOCO);
    char bloco[TAM_BLOCO];

    // Chips FTDI (0x0403) injetam 2 bytes de status de modem no início de cada pacote USB
    const jint offsetInicio = (s.vid == 0x0403) ? 2 : 0;

    QElapsedTimer cronometroEspera;
    QElapsedTimer cronometroSilencio;
    cronometroEspera.start();

    bool recebeuAlgo = false;
    bool encerrou = false;

    while (!encerrou)
    {
        const jint lidos = s.conexao.callMethod<jint>(
            "bulkTransfer",
            "(Landroid/hardware/usb/UsbEndpoint;[BII)I",
            s.endpointIn.object<jobject>(),
            arr,
            TAM_BLOCO,
            100);

        if (lidos < 0) break; // Erro de barramento ou desconexão

        if (lidos > offsetInicio)
        {
            env->GetByteArrayRegion(arr, 0, lidos, reinterpret_cast<jbyte*>(bloco));
            for (jint i = offsetInicio; i < lidos; ++i)
            {
                bufferSaida.push_back(bloco[i]);
                if (cfg.fimTransmissao != '\0' && bloco[i] == cfg.fimTransmissao)
                {
                    encerrou = true;
                    break;
                }
            }
            recebeuAlgo = true;
            cronometroSilencio.restart();
        }
        else
        {
            if (!recebeuAlgo)
            {
                if (static_cast<unsigned long>(cronometroEspera.elapsed()) >= cfg.esperaInicialMs)
                    break;
            }
            else
            {
                if (static_cast<unsigned long>(cronometroSilencio.elapsed()) >= cfg.timeoutSilencioMs)
                    break;
            }
        }
    }

    env->DeleteLocalRef(arr);
    FecharSessaoUsb(s);
    return !bufferSaida.empty();
}
bool Serial::Enviar(const std::string& nomePorta, const ConfigSerial& cfg, std::string_view dados)
{
    if (dados.empty()) return false;
    SessaoUsbAndroid s;
    if (!AbrirSessaoUsb(nomePorta, cfg, s)) return false;
    const bool ok = EscreverBulk(s, dados, 2000);
    FecharSessaoUsb(s);
    return ok;
}

bool Serial::EnviarParaLivres(const ConfigSerial& cfg, std::string_view dados)
{
    return Enviar("", cfg, dados);
}
bool Serial::EscutarContinuo(const std::string& nomePorta,
                             const ConfigSerial& cfg,
                             const std::atomic<bool>& parar,
                             CallbackRecepcao aoReceber)
{
    SessaoUsbAndroid local;
    if (!AbrirSessaoUsb(nomePorta, cfg, local)) return false;

    const jint offsetInicio = (local.vid == 0x0403) ? 2 : 0;

    {
        std::lock_guard<std::mutex> lock(g_mutexSessao);
        g_sessao = local;
    }

    QJniEnvironment env;
    constexpr jsize TAM_BLOCO = 256;
    jbyteArray arr = env->NewByteArray(TAM_BLOCO);
    char bloco[TAM_BLOCO];

    while (!parar.load(std::memory_order_relaxed))
    {
        jint lidos = 0;
        {
            std::lock_guard<std::mutex> lock(g_mutexSessao);
            if (!g_sessao.ativa) break;
            lidos = g_sessao.conexao.callMethod<jint>(
                "bulkTransfer",
                "(Landroid/hardware/usb/UsbEndpoint;[BII)I",
                g_sessao.endpointIn.object<jobject>(),
                arr,
                TAM_BLOCO,
                50);
        }

        if (lidos > offsetInicio && aoReceber)
        {
            env->GetByteArrayRegion(arr, 0, lidos, reinterpret_cast<jbyte*>(bloco));
            aoReceber(std::string_view(bloco + offsetInicio, static_cast<std::size_t>(lidos - offsetInicio)));
        }
    }

    env->DeleteLocalRef(arr);

    {
        std::lock_guard<std::mutex> lock(g_mutexSessao);
        FecharSessaoUsb(g_sessao);
    }
    return true;
}

bool Serial::EnviarComando(const std::string& nomePorta,
                           const ConfigSerial& cfg,
                           std::string_view comando)
{
    if (comando.empty()) return false;

    {
        std::lock_guard<std::mutex> lock(g_mutexSessao);
        if (g_sessao.ativa)
        {
            return EscreverBulk(g_sessao, comando, 1000);
        }
    }

    return Enviar(nomePorta, cfg, comando);
}
} // namespace TP
