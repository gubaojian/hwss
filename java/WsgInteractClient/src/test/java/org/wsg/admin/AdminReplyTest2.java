package org.wsg.admin;

import org.apache.commons.lang3.RandomStringUtils;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;
import com.wsg.admin.manager.MessageListener;
import com.wsg.admin.manager.ProtocolConst;
import com.wsg.admin.manager.WsgInteractClient;

import java.net.URI;
import java.net.URISyntaxException;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * client->server->client
 * */
public class AdminReplyTest2 {

    static  boolean showLog = false;
    static volatile long serverHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger serverReceiveMessageCount = new AtomicInteger();
    static volatile long clientReceiveMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger clientReceiveMessageCount = new AtomicInteger();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        URI serverUri = new URI("ws://127.0.0.1:9002/admin?role=admin&adminAppId=081713074824&adminAppSecret=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfw");
        String wsgId = "ws_685208380980";
        WsgInteractClient wsgInteractClient = new WsgInteractClient();
        wsgInteractClient.addWsgAdmin(wsgId, serverUri);
        wsgInteractClient.setMessageListener(new MessageListener() {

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
                wsgInteractClient.sendTextMessage(
                        (String) source.get(ProtocolConst.WSGID),
                        (String) source.get(ProtocolConst.CONNID),
                        message
               );
            }

            @Override
            public void onBinaryMessage(byte[] binary, Map<String, Object> source) {
                serverReceiveMessageCount.incrementAndGet();
                wsgInteractClient.sendBinaryMessage(
                        (String) source.get(ProtocolConst.WSGID),
                        (String) source.get(ProtocolConst.CONNID),
                        binary
                );
            }
        });
        wsgInteractClient.connect();
        URI clientUri = new URI("ws://127.0.0.1:9001/client?role=client&appId=434608808308&appSecret=mtnXNik41BYaUSNgLDxWmxoDCmUyl9El&jwtToken=eyJhbGciOiJIUzI1NiJ9.eyJjb25uSWQiOiI3ZDIyOTZjZi1hMzFlLTQ5YjctYWQwZi1hOGRhODlhOWI4NjkiLCJpYXQiOjE3NDc4ODEwODl9.bY72ZsXHB4KjnsJTFyyXV0ygZznmAuf4H51MSYGqjZU");
        WebSocketClient client = new WebSocketClient(clientUri) {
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
                System.out.println("close " + s);
            }

            @Override
            public void onError(Exception e) {
                e.printStackTrace();
            }
        };
        client.setReceiveBufferSize(2*1024*1024);
        client.connectBlocking();
        Thread.sleep(300);
        long start = System.currentTimeMillis();
        String message = RandomStringUtils.randomAlphanumeric(1024);
         byte[] bts = message.getBytes(StandardCharsets.UTF_8);
        System.out.println("client send start " + System.currentTimeMillis());
         client.send("#start_");
        RateLimit rateLimit = new RateLimit(10000*20l);
         for(int i=0; i < 10000*200; i++) {
             //client.sendFrame(FastUtf8TextFrame.createUtf8TextFrame(message));
             client.send(bts);
             rateLimit.limit();
        }
        client.send("#end_");
        System.out.println("client send message end " + (System.currentTimeMillis() - start));
    }
}
