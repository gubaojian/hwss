package com.github.wsg.client.test.tls;

import com.alibaba.fastjson2.JSON;
import com.github.wsg.client.ConnConfig;
import com.github.wsg.client.inner.WebSocketConnClient;
import com.github.wsg.client.inner.util.SSLUtil;
import com.github.wsg.client.test.config.ConnCreator;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;

import javax.net.ssl.SSLSession;
import javax.net.ssl.SSLSocketFactory;
import java.net.URISyntaxException;
import java.util.Arrays;

public class SSLUtilTest {

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        ConnConfig connConfig = ConnCreator.getClientWssConnConfig();

        SSLSocketFactory context =  SSLUtil.createCustomSslSocketFactory(connConfig);


        WebSocketClient client = new WebSocketConnClient(connConfig) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {
                super.onOpen(serverHandshake);
            }

            @Override
            public void onMessage(String message) {

            }

            @Override
            public void onClose(int i, String s, boolean b) {

            }

            @Override
            public void onError(Exception e) {

            }
        };
        client.connectBlocking();
        Thread.sleep(3000);

        client.send(ConnCreator.CMD_QUERY_CONNINFO);


    }
}
