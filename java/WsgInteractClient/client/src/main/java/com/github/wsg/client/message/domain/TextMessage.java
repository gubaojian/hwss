package com.github.wsg.client.message.domain;

public class TextMessage extends Message {
    private static final long serialVersionUID = 20250809214289333L;
    private String msg;

    public String getMsg() {
        return msg;
    }

    public void setMsg(String msg) {
        this.msg = msg;
    }

    @Override
    public void checkValid() {
        super.checkValid();
        if (msg == null) {
            throw new IllegalArgumentException(toString()  + " msg " + " can't be null");
        }
    }

    public static TextMessage createText(String wsgId, String port, String connId, String msg) {
        TextMessage text = new TextMessage();
        text.setWsgId(wsgId);
        text.setPort(port);
        text.setConnId(connId);
        text.setMsg(msg);
        return text;
    }
}
