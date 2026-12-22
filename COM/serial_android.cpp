// =============================================================================
// Arquivo:      serial_android.cpp (C:\DEV\Coletor\COM\serial_android.cpp)
// Camada:       Aquisição de Hardware (Android USB Host via JNI)
// Linhagem:     top -> Serial -> Coletora (sessão contínua + comandos)
// =============================================================================
#include "COM/serial.hpp"

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace TP
{
namespace
{
struct SessaoUsbAndroid
{
    QJniObject conexao;
    QJniObject endpointIn;
    QJniObject endpointOut;
    bool ativa = false;
};

std::mutex       g_mutexSessao;
SessaoUsbAndroid g_sessao;

QJniObject ObterUsbManager()
{
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid()) return {};

    const QJniObject servico = QJniObject::fromString("usb");
    return context.callObjectMethod(
        "getSystemService",
        "(Ljava/lang/String;)Ljava/lang/Object;",
        servico.object<jstring>());
}

bool AbrirSessaoUsb(const std::string& nomeAlvo, SessaoUsbAndroid& out)
{
    QJniObject usbManager = ObterUsbManager();
    if (!usbManager.isValid()) return false;

    QJniObject mapa = usbManager.callObjectMethod(
        "getDeviceList",
        "()Ljava/util/HashMap;");
    if (!mapa.isValid()) return false;

    QJniObject valores = mapa.callObjectMethod("values", "()Ljava/util/Collection;");
    QJniObject iter = valores.callObjectMethod("iterator", "()Ljava/util/Iterator;");

    while (iter.callMethod<jboolean>("hasNext", "()Z"))
    {
        QJniObject device = iter.callObjectMethod("next", "()Ljava/lang/Object;");
        const QString nomeDev = device.callObjectMethod<jstring>("getDeviceName").toString();
        if (!nomeAlvo.empty() && nomeDev.toStdString() != nomeAlvo)
        {
            continue;
        }

        const jboolean temPermissao = usbManager.callMethod<jboolean>(
            "hasPermission",
            "(Landroid/hardware/usb/UsbDevice;)Z",
            device.object());
        if (!temPermissao) continue;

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
                    device.object());
                if (!conn.isValid()) continue;

                const jboolean claimed = conn.callMethod<jboolean>(
                    "claimInterface",
                    "(Landroid/hardware/usb/UsbInterface;Z)Z",
                    iface.object(),
                    static_cast<jboolean>(true));
                if (!claimed)
                {
                    conn.callMethod<void>("close", "()V");
                    continue;
                }

                out.conexao     = conn;
                out.endpointIn  = epIn;
                out.endpointOut = epOut;
                out.ativa       = true;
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
        s.conexao.callMethod<void>("close", "()V");
    }
    s = {};
}

bool EscreverBulk(SessaoUsbAndroid& s, std::string_view dados, jint timeoutMs)
{
    if (!s.ativa || dados.empty()) return false;

    QJniEnvironment env;
    const jsize tam = static_cast<jsize>(dados.size());
    jbyteArray arr = env->NewByteArray(tam);
    if (!arr) return false;

    env->SetByteArrayRegion(arr, 0, tam, reinterpret_cast<const jbyte*>(dados.data()));
    const jint enviados = s.conexao.callMethod<jint>(
        "bulkTransfer",
        "(Landroid/hardware/usb/UsbEndpoint;[BII)I",
        s.endpointOut.object(),
        arr,
        tam,
        timeoutMs);
    env->DeleteLocalRef(arr);
    return enviados == tam;
}
} // namespace

std::vector<InfoPorta> Serial::ListarPortas()
{
    std::vector<InfoPorta> lista;
    QJniObject usbManager = ObterUsbManager();
    if (!usbManager.isValid()) return lista;

    QJniObject mapa = usbManager.callObjectMethod("getDeviceList", "()Ljava/util/HashMap;");
    if (!mapa.isValid()) return lista;

    QJniObject valores = mapa.callObjectMethod("values", "()Ljava/util/Collection;");
    QJniObject iter = valores.callObjectMethod("iterator", "()Ljava/util/Iterator;");

    while (iter.callMethod<jboolean>("hasNext", "()Z"))
    {
        QJniObject device = iter.callObjectMethod("next", "()Ljava/lang/Object;");
        const QString nomeDev = device.callObjectMethod<jstring>("getDeviceName").toString();
        const jboolean perm = usbManager.callMethod<jboolean>(
            "hasPermission",
            "(Landroid/hardware/usb/UsbDevice;)Z",
            device.object());

        InfoPorta info;
        info.nome  = nomeDev.toStdString();
        info.livre = (perm == JNI_TRUE);
        lista.push_back(std::move(info));
    }
    return lista;
}

bool Serial::EscutarLivres(const ConfigSerial& cfg, std::vector<char>& bufferSaida)
{
    bufferSaida.clear();
    SessaoUsbAndroid s;
    if (!AbrirSessaoUsb("", s)) return false;

    QJniEnvironment env;
    constexpr jsize TAM_BLOCO = 256;
    jbyteArray arr = env->NewByteArray(TAM_BLOCO);
    char bloco[TAM_BLOCO];

    bool recebeuAlgo = false;
    bool encerrou = false;
    const jint esperaMs = static_cast<jint>(std::max<unsigned long>(cfg.esperaInicialMs, 50));
    const jint silencioMs = static_cast<jint>(std::max<unsigned long>(cfg.timeoutSilencioMs, 50));

    while (!encerrou)
    {
        const jint timeout = recebeuAlgo ? silencioMs : esperaMs;
        const jint lidos = s.conexao.callMethod<jint>(
            "bulkTransfer",
            "(Landroid/hardware/usb/UsbEndpoint;[BII)I",
            s.endpointIn.object(),
            arr,
            TAM_BLOCO,
            timeout);
        if (lidos <= 0) break;

        recebeuAlgo = true;
        env->GetByteArrayRegion(arr, 0, lidos, reinterpret_cast<jbyte*>(bloco));
        for (jint i = 0; i < lidos; ++i)
        {
            bufferSaida.push_back(bloco[i]);
            if (cfg.fimTransmissao != '\0' && bloco[i] == cfg.fimTransmissao)
            {
                encerrou = true;
                break;
            }
        }
    }

    env->DeleteLocalRef(arr);
    FecharSessaoUsb(s);
    return !bufferSaida.empty();
}

bool Serial::Enviar(const std::string& nomePorta, const ConfigSerial&, std::string_view dados)
{
    if (dados.empty()) return false;
    SessaoUsbAndroid s;
    if (!AbrirSessaoUsb(nomePorta, s)) return false;
    const bool ok = EscreverBulk(s, dados, 2000);
    FecharSessaoUsb(s);
    return ok;
}

bool Serial::EnviarParaLivres(const ConfigSerial& cfg, std::string_view dados)
{
    return Enviar("", cfg, dados);
}

bool Serial::EscutarContinuo(const std::string& nomePorta,
                             const ConfigSerial&,
                             const std::atomic<bool>& parar,
                             CallbackRecepcao aoReceber)
{
    SessaoUsbAndroid local;
    if (!AbrirSessaoUsb(nomePorta, local)) return false;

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
                g_sessao.endpointIn.object(),
                arr,
                TAM_BLOCO,
                50);
        }

        if (lidos > 0 && aoReceber)
        {
            env->GetByteArrayRegion(arr, 0, lidos, reinterpret_cast<jbyte*>(bloco));
            aoReceber(std::string_view(bloco, static_cast<std::size_t>(lidos)));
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
