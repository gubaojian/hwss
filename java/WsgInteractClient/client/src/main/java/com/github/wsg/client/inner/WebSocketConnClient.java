package com.github.wsg.client.inner;

import com.github.wsg.client.ConnConfig;
import com.github.wsg.client.inner.util.SSLUtil;
import org.java_websocket.client.DnsResolver;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;

import javax.net.ssl.SSLParameters;
import javax.net.ssl.SSLSession;
import javax.net.ssl.SSLSocketFactory;
import java.net.InetAddress;
import java.net.URI;
import java.net.UnknownHostException;
import java.util.Arrays;

public abstract  class WebSocketConnClient extends WebSocketClient {
    private ConnConfig connConfig;

    public WebSocketConnClient(ConnConfig connConfig) {
        super(connConfig.getConnectServerUri(),  connConfig.getHttpHeaders());
        this.connConfig = connConfig;
        //设置大缓冲区，防止tls流量大时，小缓冲区导致时而异常中断，有效避免连接被异常中断关闭。
        this.setReceiveBufferSize(1024*1024);
        this.setSendBufferSize(1024*1024);
        this.setTcpNoDelay(true);
        if (connConfig.getConnectServerIp() != null) {
            this.setDnsResolver(new DnsResolver() {
                @Override
                public InetAddress resolve(URI uri) throws UnknownHostException {
                    return InetAddress.getByName(connConfig.getConnectServerIp());
                }
            });
        }
        if (connConfig.getCertFileUrl() != null && connConfig.isWssProtocol()) {
            SSLSocketFactory socketFactory = SSLUtil.createCustomSslSocketFactory(connConfig);
            if (socketFactory != null) {
                setSocketFactory(socketFactory);
            }
        }
    }

    @Override
    protected void onSetSSLParameters(SSLParameters sslParameters) {
        super.onSetSSLParameters(sslParameters);
        String[] adjustCipherSuites = SSLUtil.getAdjustCipherSuites();
        if (adjustCipherSuites != null && adjustCipherSuites.length > 0){
            sslParameters.setCipherSuites(Arrays.copyOf(adjustCipherSuites, adjustCipherSuites.length));
        }
        sslParameters.setProtocols(new String[]{"TLSv1.3"});
    }

    @Override
    public void onOpen(ServerHandshake serverHandshake) {
        if (SSLUtil.SSL_DEBUG) {
            if (hasSSLSupport()) {
                SSLSession sslSession = this.getSSLSession();
                if (sslSession != null) {
                    // 获取加密套件
                    String cipherSuite = sslSession.getCipherSuite();
                    // 获取协议版本
                    String protocol = sslSession.getProtocol();

                    System.out.println("WSS连接成功, TLS 协议版本: " + protocol + " 加密套件: " + cipherSuite);
                }
            }
        }
    }

    public ConnConfig getConnConfig() {
        return connConfig;
    }
}
