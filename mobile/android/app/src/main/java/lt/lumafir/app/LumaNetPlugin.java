package lt.lumafir.app;

import android.content.Context;
import android.net.ConnectivityManager;
import android.net.LinkAddress;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import com.getcapacitor.JSObject;
import com.getcapacitor.Plugin;
import com.getcapacitor.PluginCall;
import com.getcapacitor.PluginMethod;
import com.getcapacitor.annotation.CapacitorPlugin;
import java.net.Inet4Address;

/** Reports the phone's Wi-Fi IPv4 address so the app can scan for controllers. */
@CapacitorPlugin(name = "LumaNet")
public class LumaNetPlugin extends Plugin {

    @PluginMethod
    public void wifi(PluginCall call) {
        JSObject result = new JSObject();
        ConnectivityManager manager = (ConnectivityManager) getContext().getSystemService(Context.CONNECTIVITY_SERVICE);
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
}
