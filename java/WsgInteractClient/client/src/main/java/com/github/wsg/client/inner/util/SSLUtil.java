package com.github.wsg.client.inner.util;

import com.github.wsg.client.ConnConfig;

import javax.net.ssl.SSLContext;
import javax.net.ssl.SSLSocketFactory;
import javax.net.ssl.TrustManagerFactory;
import javax.net.ssl.X509TrustManager;
import java.io.InputStream;
import java.net.URL;
import java.security.KeyStore;
import java.security.cert.CertificateException;
import java.security.cert.CertificateFactory;
import java.security.cert.X509Certificate;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public class SSLUtil {

    public static SSLSocketFactory createCustomSslSocketFactory(ConnConfig connConfig) {
        if (connConfig.getCertFileUrl() == null) {
            return  null;
        }
        URL fileUrl = connConfig.getCertFileUrl();
        try(InputStream certIn =  fileUrl.openStream())  {

            X509TrustManager systemTrustManager = null;
            if (connConfig.isTrustSystemCert()) {
                //系统默认证书
                TrustManagerFactory defaultTmf = TrustManagerFactory.getInstance(
                        TrustManagerFactory.getDefaultAlgorithm()
                );
                defaultTmf.init((KeyStore) null);

                for (javax.net.ssl.TrustManager tm : defaultTmf.getTrustManagers()) {
                    if (tm instanceof X509TrustManager) {
                        systemTrustManager = (X509TrustManager) tm;
                        break;
                    }
                }
            }

            X509TrustManager customTrustManager = null;
            {
                KeyStore trustStore = KeyStore.getInstance(KeyStore.getDefaultType());
                trustStore.load(null);
                CertificateFactory cf = CertificateFactory.getInstance("X.509");

                X509Certificate customCert = (X509Certificate) cf.generateCertificate(certIn);

                // check date valid
                try {
                    customCert.checkValidity();
                } catch (Exception e) {
                    throw new IllegalArgumentException( fileUrl + " custom cert file is invalid ",  e);
                }

                trustStore.setCertificateEntry("custom-cert", customCert); // 添加证书

                TrustManagerFactory customTmf = TrustManagerFactory.getInstance(
                        TrustManagerFactory.getDefaultAlgorithm()
                );
                customTmf.init(trustStore);
                for (javax.net.ssl.TrustManager tm : customTmf.getTrustManagers()) {
                    if (tm instanceof X509TrustManager) {
                        customTrustManager = (X509TrustManager) tm;
                        break;
                    }
                }
            }

            if (customTrustManager == null)  {
                return null;
            }

            SSLContext sslContext = SSLContext.getInstance("TLS");
            sslContext.init(null, new X509TrustManager[]{new CustomTrustTrustManager(
                    systemTrustManager,
                    customTrustManager
            )}, null);
            return sslContext.getSocketFactory();
        } catch (Exception e) {
           throw new RuntimeException("error create custom SSL SocketFactory" + e.getMessage(),  e);
        }
    }

    private static  class CustomTrustTrustManager implements X509TrustManager {

        private final X509TrustManager systemTrustManager;  // 系统默认信任管理器
        private final X509TrustManager customTrustManager;

        private CustomTrustTrustManager(X509TrustManager systemTrustManager, X509TrustManager customTrustManager) {
            this.systemTrustManager = systemTrustManager;
            this.customTrustManager = customTrustManager;
            if (customTrustManager == null) {
                throw new IllegalArgumentException("customTrustManager should not be null");
            }
        }

        @Override
        public void checkClientTrusted(X509Certificate[] chain, String authType) throws CertificateException {
            if (systemTrustManager != null) {
                try {
                    customTrustManager.checkClientTrusted(chain, authType);
                } catch (CertificateException e) {
                    systemTrustManager.checkClientTrusted(chain, authType);
                }
            } else {
                customTrustManager.checkClientTrusted(chain, authType);
            }
        }

        @Override
        public void checkServerTrusted(X509Certificate[] chain, String authType) throws CertificateException {
            if (systemTrustManager != null) {
                try {
                    customTrustManager.checkServerTrusted(chain, authType);
                } catch (CertificateException e) {
                    systemTrustManager.checkServerTrusted(chain, authType);
                }
            } else {
                customTrustManager.checkServerTrusted(chain, authType);
            }
        }

        @Override
        public X509Certificate[] getAcceptedIssuers() {
            if (systemTrustManager == null) {
                return customTrustManager.getAcceptedIssuers();
            }
            X509Certificate[] systemIssuers = systemTrustManager.getAcceptedIssuers();
            X509Certificate[] customIssuers = customTrustManager.getAcceptedIssuers();

            List<X509Certificate> allIssuers = new ArrayList<>();
            allIssuers.addAll(Arrays.asList(customIssuers));
            allIssuers.addAll(Arrays.asList(systemIssuers));

            return allIssuers.toArray(new X509Certificate[0]);
        }
    }
}
