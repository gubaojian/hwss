package org.wsg.admin;

import org.apache.commons.lang3.RandomStringUtils;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;
import org.wsg.admin.manager.MessageListener;
import org.wsg.admin.manager.ProtocolKeys;
import org.wsg.admin.manager.WsgInteractService;

import java.net.URI;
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
        URI serverUri = new URI("ws://127.0.0.1:9001/wsg?role=admin&adminAppId=081713074824&adminAppToken=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfw");
        String wsgId = "ws_685208380980";
        WsgInteractService wsgInteractService = new WsgInteractService();
        wsgInteractService.addWsgAdmin(wsgId, serverUri);
        wsgInteractService.setMessageListener(new MessageListener() {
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
                wsgInteractService.sendTextMessage(
                        (String) source.get(ProtocolKeys.WSGID),
                        (String) source.get(ProtocolKeys.CONNID),
                        message
               );
            }

            @Override
            public void onBinaryMessage(byte[] message, Map<String, Object> source) {

            }
        });
        wsgInteractService.connect();
        URI clientUri = new URI("ws://127.0.0.1:9001/wsg?role=client&appId=434608808308&appToken=mtnXNik41BYaUSNgLDxWmxoDCmUyl9El");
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
                            + serverReceiveMessageCount);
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
        Thread.sleep(300);
        long start = System.currentTimeMillis();
        String message = RandomStringUtils.randomAlphanumeric(1024);

         for(int m=0; m<1000; m++) {

             client.send("#start_");
             for (int i = 0; i < 10000 * 200; i++) {
                 client.sendFrame(FastUtf8TextFrame.createUtf8TextFrame(message));
             }

             client.send("#end_");
             Thread.sleep(60*1000);
             System.gc();
         }
        System.out.println("client send message end " + (System.currentTimeMillis() - start));
    }
}
