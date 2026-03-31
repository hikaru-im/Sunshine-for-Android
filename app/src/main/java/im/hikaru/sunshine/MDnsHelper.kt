package im.hikaru.sunshine

import android.content.Context
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo

class MDnsHelper(context: Context) {

    private val nsdManager = context.getSystemService(Context.NSD_SERVICE) as NsdManager
    private var registrationListener: NsdManager.RegistrationListener? = null

    fun register(serverInfo: ServerInfo, onResult: (String) -> Unit) {
        unregister()

        val serviceInfo = NsdServiceInfo().apply {
            serviceType = "_nvstream._tcp"
            serviceName = serverInfo.hostname
            port = serverInfo.port
            setAttribute("vn", "LizardByte")
            setAttribute("hn", serverInfo.hostname)
            val maxBitrateMbps = if (serverInfo.maxBitrateKbps > 0)
                (serverInfo.maxBitrateKbps / 1000).toString() else "0"
            setAttribute("mc", maxBitrateMbps)
        }

        val listener = object : NsdManager.RegistrationListener {
            override fun onServiceRegistered(serviceInfo: NsdServiceInfo) {
                onResult("${serverInfo.hostname} (${serverInfo.port}) - Ready")
            }

            override fun onRegistrationFailed(serviceInfo: NsdServiceInfo, errorCode: Int) {
                onResult("mDNS registration failed ($errorCode)")
            }

            override fun onServiceUnregistered(serviceInfo: NsdServiceInfo) {}

            override fun onUnregistrationFailed(serviceInfo: NsdServiceInfo, errorCode: Int) {}
        }
        registrationListener = listener

        try {
            nsdManager.registerService(serviceInfo, NsdManager.PROTOCOL_DNS_SD, listener)
        } catch (_: Exception) {
            onResult("mDNS not available")
        }
    }

    fun unregister() {
        try {
            registrationListener?.let { nsdManager.unregisterService(it) }
        } catch (_: Exception) {}
        registrationListener = null
    }
}
