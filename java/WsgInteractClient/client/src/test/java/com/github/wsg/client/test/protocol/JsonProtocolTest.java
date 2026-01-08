package com.github.wsg.client.test.protocol;


import org.apache.commons.lang3.RandomStringUtils;
import com.github.wsg.client.inner.protocol.PackerProtocol;

import java.nio.charset.StandardCharsets;
import java.util.UUID;

public class JsonProtocolTest {
    public static void main(String[] args) {
        String message = RandomStringUtils.randomAlphanumeric(1024);
        String wsgId2 =  "ws_685208380980";
        String connId = UUID.randomUUID().toString();
        PackerProtocol protocol = new PackerProtocol();
        /**
        String packMessage = new String(protocol.packText(wsgId2, connId, message).toNoneShareBuffer(), StandardCharsets.UTF_8);
        System.out.println(packMessage);
        if (!packMessage.startsWith("{\"wsgId")) {
            throw new RuntimeException("json key order should start withs wsgId, to improve performance");
        }*/
    }
}
