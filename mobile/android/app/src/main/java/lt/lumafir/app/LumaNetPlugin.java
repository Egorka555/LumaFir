package lt.lumafir.app;

import android.content.Context;
import android.net.ConnectivityManager;
import android.net.LinkAddress;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.NetworkRequest;
import android.net.wifi.WifiNetworkSpecifier;
import android.os.Build;
import com.getcapacitor.JSObject;
import com.getcapacitor.Plugin;
import com.getcapacitor.PluginCall;
import com.getcapacitor.PluginMethod;
import com.getcapacitor.annotation.CapacitorPlugin;
import java.net.Inet4Address;

/**
 * Network helpers: the phone's Wi-Fi IPv4 address for the controller scan, and
 * joining a new garland's "GyverTwink Setup" access point. That network has no
 * internet, so after joining, the app process is bound to it until leaveSetup.
 */
@CapacitorPlugin(name = "LumaNet")
public class LumaNetPlugin extends Plugin {

    private ConnectivityManager.NetworkCallback setupCallback;

    private ConnectivityManager manager() {
        return (ConnectivityManager) getContext().getSystemService(Context.CONNECTIVITY_SERVICE);
    }

    @PluginMethod
    public void wifi(PluginCall call) {
        JSObject result = new JSObject();
        ConnectivityManager manager = manager();
        if (manager != null) {
            for (Network network : manager.getAllNetworks()) {
                NetworkCapabilities capabilities = manager.getNetworkCapabilities(network);
                // A VPN running over Wi-Fi also reports TRANSPORT_WIFI; its tunnel address
                // is not the home network, so only the Wi-Fi network itself is used.
                if (capabilities == null || !capabilities.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)
                    || capabilities.hasTransport(NetworkCapabilities.TRANSPORT_VPN)) continue;
                LinkProperties link = manager.getLinkProperties(network);
                if (link == null) continue;
                for (LinkAddress address : link.getLinkAddresses()) {
                    if (address.getAddress() instanceof Inet4Address && address.getAddress().isSiteLocalAddress()) {
                        result.put("address", address.getAddress().getHostAddress());
                        result.put("prefixLength", address.getPrefixLength());
                        call.resolve(result);
                        return;
                    }
                }
            }
        }
        call.resolve(result);
    }

    /**
     * Ask Android to join the setup access point. The system shows its own
     * "connect to device" dialog; the call resolves once the phone is on that
     * network, or rejects with setup_not_found / setup_old_android.
     */
    @PluginMethod
    public void joinSetup(PluginCall call) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.Q) {
            call.reject("Android 10 or newer is needed", "setup_old_android");
            return;
        }
        String ssid = call.getString("ssid", "GyverTwink Setup");
        String password = call.getString("password", "");
        int timeoutMs = call.getInt("timeoutMs", 60000);
        ConnectivityManager manager = manager();
        releaseSetup(manager);
        WifiNetworkSpecifier.Builder specifier = new WifiNetworkSpecifier.Builder().setSsid(ssid);
        if (password != null && !password.isEmpty()) specifier.setWpa2Passphrase(password);
        NetworkRequest request = new NetworkRequest.Builder()
            .addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
            .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
            .setNetworkSpecifier(specifier.build())
            .build();
        final boolean[] answered = {false};
        setupCallback = new ConnectivityManager.NetworkCallback() {
            @Override
            public void onAvailable(Network network) {
                manager.bindProcessToNetwork(network);
                if (answered[0]) return;
                answered[0] = true;
                call.resolve();
            }

            @Override
            public void onUnavailable() {
                setupCallback = null;
                if (answered[0]) return;
                answered[0] = true;
                call.reject("Setup network not found", "setup_not_found");
            }

            @Override
            public void onLost(Network network) {
                manager.bindProcessToNetwork(null);
            }
        };
        manager.requestNetwork(request, setupCallback, timeoutMs);
    }

    /** Leave the setup network and return the app to the phone's normal network. */
    @PluginMethod
    public void leaveSetup(PluginCall call) {
        releaseSetup(manager());
        call.resolve();
    }

    private void releaseSetup(ConnectivityManager manager) {
        manager.bindProcessToNetwork(null);
        if (setupCallback != null) {
            try {
                manager.unregisterNetworkCallback(setupCallback);
            } catch (IllegalArgumentException ignored) {
                // Already released by the system.
            }
            setupCallback = null;
        }
    }

    @Override
    protected void handleOnDestroy() {
        releaseSetup(manager());
    }
}
