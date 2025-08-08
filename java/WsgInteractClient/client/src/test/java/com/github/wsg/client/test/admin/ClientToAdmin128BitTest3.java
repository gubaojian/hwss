package com.github.wsg.client.test.admin;

import com.github.wsg.client.ConnConfig;
import com.github.wsg.client.inner.WebSocketConnClient;
import com.github.wsg.client.test.config.ConnCreator;
import org.apache.commons.lang3.RandomStringUtils;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;
import com.github.wsg.client.OnMessageListener;
import com.github.wsg.client.WsgInteractClient;

import java.net.URI;
import java.net.URISyntaxException;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

public class ClientToAdmin128BitTest3 {

    static  boolean showLog = false;
    static volatile long serverHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger serverReceiveMessageCount = new AtomicInteger();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        ConnConfig connConfig = ConnCreator.getAdminWsConnConfig();
        WsgInteractClient wsgInteractClient = new WsgInteractClient();
        wsgInteractClient.addWsgAdmin(connConfig);
        wsgInteractClient.setMessageListener(new OnMessageListener() {
            @Override
            public void onTextMessage(String message, Map<String, Object> source) {
                if (message.startsWith("#start_")) {
                    serverHandlerMessageStart = System.currentTimeMillis();
                }
                if (message.startsWith("#end_")) {
                    System.out.println("server receive message end " + (System.currentTimeMillis() - serverHandlerMessageStart));
                }
            }

            @Override
            public void onBinaryMessage(byte[] message, Map<String, Object> source) {

            }
        });
        wsgInteractClient.connect();
        WebSocketClient client =  new WebSocketConnClient(ConnCreator.getClientWsConnConfig()) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String s) {
                serverReceiveMessageCount.incrementAndGet();
                if (serverReceiveMessageCount.get() % 10000 == 0) {
                    System.out.println("client receive messageCount  " + serverReceiveMessageCount
                    + " " + (System.currentTimeMillis() - serverHandlerMessageStart));
                }
                if (s.startsWith("#end_") ||  showLog) {
                    System.out.println("client receive messageCount end message " + serverReceiveMessageCount);
                    showLog = true;
                }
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
        String message = RandomStringUtils.randomAlphanumeric(128);
         client.send("#start_");
         for(int i=0; i < 10000*200; i++) {
             client.sendFrame(FastUtf8TextFrame.createUtf8TextFrame(message));
        }
        client.send("#end_");
        System.out.println("client send message end " + (System.currentTimeMillis() - start));
    }
}
