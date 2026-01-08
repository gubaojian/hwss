package com.github.wsg.client.test.wss;

import com.github.wsg.client.ConnConfig;
import com.github.wsg.client.OnMessageListener;
import com.github.wsg.client.WsgInteractClient;
import com.github.wsg.client.WsgProtocolConstant;
import com.github.wsg.client.inner.WebSocketConnClient;
import com.github.wsg.client.message.domain.BinaryMessage;
import com.github.wsg.client.message.domain.TextMessage;
import com.github.wsg.client.test.config.ConnCreator;
import org.apache.commons.lang3.RandomStringUtils;
import org.java_websocket.client.WebSocketClient;

import java.net.URISyntaxException;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * client->server->client
 * */
public class AdminReplyToWssClientTest {

    static  boolean showLog = false;
    static volatile long serverHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger serverReceiveMessageCount = new AtomicInteger();
    static volatile long clientReceiveMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger clientReceiveMessageCount = new AtomicInteger();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        ConnConfig connConfig = ConnCreator.getAdminWssConnConfig();
        WsgInteractClient wsgInteractClient = new WsgInteractClient();
        wsgInteractClient.addWsgAdmin(connConfig);
        wsgInteractClient.setMessageListener(new OnMessageListener() {

            @Override
            public void onTextMessage(String message, Map<String, Object> source) {
                if ( message.startsWith("#start_")) {
                    serverHandlerMessageStart = System.currentTimeMillis();
                }
                serverReceiveMessageCount.incrementAndGet();
                if(message.startsWith("#end_")) {
                    System.out.println("server receive message end " +
                            (System.currentTimeMillis() - serverHandlerMessageStart)
                            + " receive message " + serverReceiveMessageCount.get()
                    );
                }

                wsgInteractClient.sendTextMessage(TextMessage.createText(
                        (String) source.get(WsgProtocolConstant.WSGID),
                        (String) source.get(WsgProtocolConstant.PORT),
                        (String) source.get(WsgProtocolConstant.CONNID),
                        message
                )
               );
            }

            @Override
            public void onBinaryMessage(byte[] binary, Map<String, Object> source) {
                serverReceiveMessageCount.incrementAndGet();

                wsgInteractClient.sendBinaryMessage(BinaryMessage.createBinary(
                                (String) source.get(WsgProtocolConstant.WSGID),
                                (String) source.get(WsgProtocolConstant.PORT),
                                (String) source.get(WsgProtocolConstant.CONNID),
                                binary
                        )
                );

            }
        });
        wsgInteractClient.connect();
        WebSocketClient client = new WebSocketConnClient(ConnCreator.getClientWssConnConfig()) {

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
                            + clientReceiveMessageCount);
                    showLog = true;
                    System.out.println("client receive end " + System.currentTimeMillis());
                }
            }

            @Override
            public void onMessage(ByteBuffer bytes) {
                super.onMessage(bytes);
                clientReceiveMessageCount.incrementAndGet();
            }

            @Override
            public void onClose(int i, String s, boolean b) {
                System.out.println("client close " + s + " " + b  + "  " + i);
            }

            @Override
            public void onError(Exception e) {
                e.printStackTrace();
            }
        };
        client.setReceiveBufferSize(2*1024*1024);
        client.connectBlocking();
        Thread.sleep(2000);
        long start = System.currentTimeMillis();
        String message = RandomStringUtils.randomAlphanumeric(1024);
        System.out.println(message);
         byte[] bts = message.getBytes(StandardCharsets.UTF_8);
         System.out.println(message);
        System.out.println("client send start " + System.currentTimeMillis());
         client.send("#start_");
         for(int i=0; i < 10000*200; i++) {
             client.send(bts);
        }
        client.send("#end_");
        System.out.println("client send message end " + (System.currentTimeMillis() - start));
    }
}
