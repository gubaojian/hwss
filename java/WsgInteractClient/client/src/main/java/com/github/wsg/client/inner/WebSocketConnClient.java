package com.github.wsg.client.inner;

import com.github.wsg.client.ConnConfig;
import com.github.wsg.client.inner.util.SSLUtil;
import org.java_websocket.client.DnsResolver;
import org.java_websocket.client.WebSocketClient;

import javax.net.ssl.SSLSocketFactory;
import java.net.InetAddress;
import java.net.URI;
import java.net.UnknownHostException;

public abstract  class WebSocketConnClient extends WebSocketClient {
    private ConnConfig connConfig;

    public WebSocketConnClient(ConnConfig connConfig) {
        super(connConfig.getConnectServerUri(),  connConfig.getHttpHeaders());
        this.connConfig = connConfig;
        //设置大缓冲区，防止tls流量大时，小缓冲区导致时而异常中断，有效避免连接被异常中断关闭。
        this.setReceiveBufferSize(1024*1024);
        this.setSendBufferSize(512*1024);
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

    public ConnConfig getConnConfig() {
        return connConfig;
    }
}
