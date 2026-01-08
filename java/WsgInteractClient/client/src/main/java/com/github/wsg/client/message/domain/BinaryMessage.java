package com.github.wsg.client.message.domain;

public class BinaryMessage extends Message {
    private static final long serialVersionUID = 20250811214289333L;
    private byte[] msg;

    public byte[] getMsg() {
        return msg;
    }

    public void setMsg(byte[] msg) {
        this.msg = msg;
    }

    @Override
    public void checkValid() {
        super.checkValid();
        if (msg == null) {
            throw new IllegalArgumentException(toString()  + " msg " + " can't be null");
        }
    }

    public static BinaryMessage createBinary(String wsgId, String port, String connId, byte[] msg) {
        BinaryMessage binary = new BinaryMessage();
        binary.setWsgId(wsgId);
        binary.setPort(port);
        binary.setConnId(connId);
        binary.setMsg(msg);
        return binary;
    }
}
