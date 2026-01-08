package com.github.wsg.client.test.admin;

import com.github.wsg.client.ConnConfig;
import com.github.wsg.client.WsgProtocolConstant;
import com.github.wsg.client.inner.WebSocketConnClient;
import com.github.wsg.client.message.domain.TextMessage;
import com.github.wsg.client.test.config.ConnCreator;
import org.apache.commons.lang3.RandomStringUtils;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;
import com.github.wsg.client.OnMessageListener;
import com.github.wsg.client.WsgInteractClient;

import java.net.URISyntaxException;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * client->server->client
 * */
public class AdminWsManagerMemoryTest {

    static  boolean showLog = false;
    static volatile long serverHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger serverReceiveMessageCount = new AtomicInteger();
    static volatile long clientReceiveMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger clientReceiveMessageCount = new AtomicInteger();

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
                serverReceiveMessageCount.incrementAndGet();
                if (message.startsWith("#end_")) {
                    System.out.println("server receive message end " +
                            (System.currentTimeMillis() - serverHandlerMessageStart)
                            + " receive message " + serverReceiveMessageCount.get()
                    );
                }
                TextMessage replay = new TextMessage();
                replay.setWsgId( (String) source.get(WsgProtocolConstant.WSGID));
                replay.setPort("9001");
                replay.setConnId((String) source.get(WsgProtocolConstant.CONNID));
                replay.setMsg(message);
                wsgInteractClient.sendTextMessage(replay);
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
                clientReceiveMessageCount.incrementAndGet();
                if (clientReceiveMessageCount.get() % 10000 == 0) {
                    System.out.println("client receive messageCount  " + clientReceiveMessageCount
                    + " " + (System.currentTimeMillis() - serverHandlerMessageStart));
                }
                if (s.startsWith("#end_") ||  showLog) {
                    System.out.println("client receive message end  "
                            + (System.currentTimeMillis()-serverHandlerMessageStart)
                            + " message count "
                            + serverReceiveMessageCount);
                    showLog = true;
                }
            }

            @Override
            public void onClose(int i, String s, boolean b) {
                System.out.println("close " + s);
            }

            @Override
            public void onError(Exception e) {
                e.printStackTrace();
            }
        };
        client.connectBlocking();
        Thread.sleep(1000);
        long start = System.currentTimeMillis();
        String message = RandomStringUtils.randomAlphanumeric(1024);

         for(int m=0; m<1000; m++) {

             client.send("#start_");
             for (int i = 0; i < 10000 * 200; i++) {
                 client.sendFrame(FastUtf8TextFrame.createUtf8TextFrame(message));
             }

             client.send("#end_");
             Thread.sleep(30*1000);
             System.gc();
         }
        System.out.println("client send message end " + (System.currentTimeMillis() - start));
    }
}
