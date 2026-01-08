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
    public static boolean SSL_DEBUG = false;
    public static boolean ENBALE_ADJUST_SSL_CLIPER_ORDER = true;
    private static  String[] adjustCipherSuites = null;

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

            SSLContext sslContext = SSLContext.getInstance("TLSv1.3");
            sslContext.init(null, new X509TrustManager[]{new CustomTrustTrustManager(
                    systemTrustManager,
                    customTrustManager
            )}, null);
            SSLSocketFactory sslSocketFactory = sslContext.getSocketFactory();
            if (SSL_DEBUG) {
                System.out.println("默认支持加密套件如下：");
                System.out.println(Arrays.toString(sslSocketFactory.getSupportedCipherSuites()));
            }
            initAdjustCipherSuites(sslSocketFactory);
            return sslSocketFactory;
        } catch (Exception e) {
           throw new RuntimeException("error create custom SSL SocketFactory" + e.getMessage(),  e);
        }
    }

    /**
     * 指定加密算法使用顺序，优先使用 TLS_AES_128_GCM_SHA256，优化大数据量的传输性能。
     * */
    private static void initAdjustCipherSuites(SSLSocketFactory sslSocketFactory) {
        if (adjustCipherSuites != null) {
            if (SSL_DEBUG) {
                System.out.println("调整后加密套件顺序如下：");
                System.out.println(Arrays.toString(adjustCipherSuites));
            }
            return;
        }
        if (!ENBALE_ADJUST_SSL_CLIPER_ORDER) {
            return;
        }
        String[] supportCipherSuites = sslSocketFactory.getSupportedCipherSuites();
        List<String> defaultSupportCipherSuitesList = Arrays.asList(supportCipherSuites);

        //TLS1.3 默认顺序：TLS_AES_256_GCM_SHA384, TLS_AES_128_GCM_SHA256, TLS_CHACHA20_POLY1305_SHA256
        //优先使用 TLS_AES_128_GCM_SHA256 的算法，提示大数据量数据交互速度，
        final List<String> orderedCipherSuitesList = new ArrayList<>();
        orderedCipherSuitesList.add("TLS_AES_128_GCM_SHA256");

        List<String> supportCipherSuitesList = new ArrayList<>();
        
        //按预先排好的顺序添加。
        for(String orderedCipherSuite : orderedCipherSuitesList) {
             if (defaultSupportCipherSuitesList.contains(orderedCipherSuite)) {
                  supportCipherSuitesList.add(orderedCipherSuite);
             }
        }

        for(String cipherSuite: supportCipherSuites) {
            if (!supportCipherSuitesList.contains(cipherSuite)) {
                supportCipherSuitesList.add(cipherSuite);
            }
        }
        adjustCipherSuites = supportCipherSuitesList.toArray(new String[0]);
        if (SSL_DEBUG) {
            System.out.println("调整后加密套件顺序如下：");
            System.out.println(Arrays.toString(adjustCipherSuites));
        }
    }

    public static String[] getAdjustCipherSuites() {
        return adjustCipherSuites;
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
