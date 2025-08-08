package com.github.wsg.client.test.plain;

import org.apache.commons.lang3.RandomStringUtils;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;

import java.net.URI;
import java.net.URISyntaxException;
import java.nio.charset.StandardCharsets;

public class ClientSenderTest {
    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        URI clientUri = new URI("ws://127.0.0.1:9001/wsg?role=client&appId=434608808308&appToken=mtnXNik41BYaUSNgLDxWmxoDCmUyl9El");
        WebSocketClient client = new WebSocketClient(clientUri) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String s) {

            }

            @Override
            public void onClose(int i, String s, boolean b) {

            }

            @Override
            public void onError(Exception e) {

            }
        };
        client.connectBlocking();
        long start = System.currentTimeMillis();
        String message = RandomStringUtils.randomAlphanumeric(1024);
        client.send("#start_");
        for(int i=0; i < 10000; i++) {
            client.send(message.getBytes(StandardCharsets.UTF_8));
        }
        client.send("#end_");
        System.out.println("client send message end " + (System.currentTimeMillis() - start));
    }
}
