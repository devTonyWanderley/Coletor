// =============================================================================
// Arquivo:      porta_serial_android.cpp (COM/porta_serial_android.cpp)
// Camada:       Aquisição de Hardware (Android USB Host / OTG via JNI - RAII)
// Linhagem:     Fatoração Etapa 3 (Implementação da base PortaSerial)
// =============================================================================
#include "COM/porta_serial.hpp"

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

#include <cstring>

namespace TP
{
struct PortaSerial::Impl
{
    QJniObject conexao;
    QJniObject usbInterface;
    QJniObject endpointIn;
    QJniObject endpointOut;
    int vid = 0;
    bool aberta = false;
};

namespace
{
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
        // 1. Inicialização obrigatória (ativa os buffers RX/TX e clocks internos)
        conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                 0x40, 0xA1, 0xC29C, 0xB2B9, nullptr, 0, 500);

        // 2. Configura baud rate (registrador 0x1312) e reset do prescaler (0x0F2C)
        int baudReg = 0xB202; // 9600 bps
        int offsetReg = 0x0008;
        switch (cfg.baudRate)
        {
        case 2400:   baudReg = 0xD901; offsetReg = 0x0038; break;
        case 4800:   baudReg = 0x6402; offsetReg = 0x001F; break;
        case 9600:   baudReg = 0xB202; offsetReg = 0x0013; break;
        case 19200:  baudReg = 0xD902; offsetReg = 0x000D; break;
        case 38400:  baudReg = 0x6403; offsetReg = 0x000A; break;
        case 57600:  baudReg = 0x9803; offsetReg = 0x0008; break;
        case 115200: baudReg = 0xCC03; offsetReg = 0x0007; break;
        default:     baudReg = 0xB202; offsetReg = 0x0013; break;
        }
        conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                 0x40, 0x9A, 0x1312, baudReg, nullptr, 0, 500);
        conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                 0x40, 0x9A, 0x0F2C, offsetReg, nullptr, 0, 500);

        // 3. Habilita controle de fluxo / pinos internos (registrador 0x2727)
        conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                 0x40, 0x9A, 0x2727, 0x0000, nullptr, 0, 500);

        // 4. Configura formato de quadro (LCR 0x2518: 0xC3 = RX+TX ativos, 8N1)
        int lcr = 0xC0;
        if (cfg.byteSize == 8) lcr |= 0x03;
        else if (cfg.byteSize == 7) lcr |= 0x02;
        if (cfg.stopBits == 2) lcr |= 0x04;
        if (cfg.parity == 1) lcr |= 0x08;
        else if (cfg.parity == 2) lcr |= 0x18;

        conexao.callMethod<jint>("controlTransfer", "(IIII[BII)I",
                                 0x40, 0x9A, 0x2518, lcr, nullptr, 0, 500);

        // 5. Ativa DTR e RTS (alguns cabos CH340 usam DTR/RTS para alimentar o transceiver RS-232)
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
} // namespace
PortaSerial::PortaSerial() : m_impl(std::make_unique<Impl>()) {}

PortaSerial::~PortaSerial()
{
    Fechar();
}

PortaSerial::PortaSerial(PortaSerial&&) noexcept = default;
PortaSerial& PortaSerial::operator=(PortaSerial&&) noexcept = default;

std::vector<InfoPorta> PortaSerial::ListarPortas()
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

bool PortaSerial::Abrir(const std::string& nomePorta, const ConfigSerial& cfg)
{
    Fechar();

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

        if (!nomePorta.empty() && nomeDev != nomePorta && nomeChip != nomePorta)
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

                m_impl->conexao      = conn;
                m_impl->usbInterface = iface;
                m_impl->endpointIn   = epIn;
                m_impl->endpointOut  = epOut;
                m_impl->vid          = vid;
                m_impl->aberta       = true;
                return true;
            }
        }
    }
    return false;
}
void PortaSerial::Fechar() noexcept
{
    if (!m_impl) return;

    if (m_impl->conexao.isValid())
    {
        if (m_impl->usbInterface.isValid())
        {
            m_impl->conexao.callMethod<jboolean>(
                "releaseInterface",
                "(Landroid/hardware/usb/UsbInterface;)Z",
                m_impl->usbInterface.object<jobject>());
        }
        m_impl->conexao.callMethod<void>("close", "()V");
    }

    m_impl->conexao      = {};
    m_impl->usbInterface = {};
    m_impl->endpointIn   = {};
    m_impl->endpointOut  = {};
    m_impl->vid          = 0;
    m_impl->aberta       = false;
}

bool PortaSerial::EstaAberta() const noexcept
{
    return m_impl && m_impl->aberta;
}

int PortaSerial::Ler(std::span<char> destino, unsigned long timeoutMs)
{
    if (!EstaAberta() || destino.empty()) return -1;

    const jint offsetInicio = (m_impl->vid == 0x0403) ? 2 : 0;
    const jsize tamReq = static_cast<jsize>(destino.size()) + offsetInicio;

    QJniEnvironment env;
    jbyteArray arr = env->NewByteArray(tamReq);
    if (!arr) return -1;

    const jint lidos = m_impl->conexao.callMethod<jint>(
        "bulkTransfer",
        "(Landroid/hardware/usb/UsbEndpoint;[BII)I",
        m_impl->endpointIn.object<jobject>(),
        arr,
        tamReq,
        static_cast<jint>(timeoutMs));

    if (lidos <= offsetInicio)
    {
        env->DeleteLocalRef(arr);
        return 0; // Timeout (Android retorna -1 quando não há dados no prazo)
    }

    const jint uteis = lidos - offsetInicio;
    env->GetByteArrayRegion(arr, offsetInicio, uteis, reinterpret_cast<jbyte*>(destino.data()));
    env->DeleteLocalRef(arr);

    return static_cast<int>(uteis);
}

bool PortaSerial::Escrever(std::string_view dados, unsigned long timeoutMs)
{
    if (!EstaAberta() || dados.empty()) return false;

    QJniEnvironment env;
    const char* ptr = dados.data();
    std::size_t restante = dados.size();

    while (restante > 0)
    {
        const jsize tamBloco = (restante > 1024) ? 1024 : static_cast<jsize>(restante);
        jbyteArray arr = env->NewByteArray(tamBloco);
        if (!arr) return false;

        env->SetByteArrayRegion(arr, 0, tamBloco, reinterpret_cast<const jbyte*>(ptr));
        const jint enviados = m_impl->conexao.callMethod<jint>(
            "bulkTransfer",
            "(Landroid/hardware/usb/UsbEndpoint;[BII)I",
            m_impl->endpointOut.object<jobject>(),
            arr,
            tamBloco,
            static_cast<jint>(timeoutMs));
        env->DeleteLocalRef(arr);

        if (enviados <= 0) return false;

        ptr += enviados;
        restante -= static_cast<std::size_t>(enviados);
    }

    return true;
}
} // namespace TP