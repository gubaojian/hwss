//
// Created by efurture on 25-8-9.
//

#ifndef UNPACK_PACK_PROTOCOL_PARSER_H
#define UNPACK_PACK_PROTOCOL_PARSER_H
#include "../config/app_config.h"
#include "io_output_input.h"
#include "../common/ShortStringPool.h"
#include "simdjson/simdjson.h"
#include "yyjson.h"

namespace wsg {
    namespace gateway {
        constexpr size_t poolBufferSize = 128 * 1024;
        extern thread_local std::shared_ptr<char[]> encodeJsonBuffer;

        class PackProtocol {
        public:
            static std::shared_ptr<std::string> jsonPackCmdQueryConn(const std::string &connId,
                                                                     const std::string &wsgBusId) {
                yyjson_alc alc;
                char *jsonBuf = (char *) encodeJsonBuffer.get();
                yyjson_alc_pool_init(&alc, jsonBuf, poolBufferSize);

                yyjson_mut_doc *doc = yyjson_mut_doc_new(&alc);
                yyjson_mut_val *jsonRoot = yyjson_mut_obj(doc);
                yyjson_mut_doc_set_root(doc, jsonRoot);
                yyjson_mut_obj_add_strn(doc, jsonRoot, "wsgBusId", wsgBusId.data(), wsgBusId.size());
                yyjson_mut_obj_add_strn(doc, jsonRoot, "connId", connId.data(),
                                        connId.size());
                yyjson_mut_obj_add_str(doc, jsonRoot, "action", "cmdQueryConnInfo");

                size_t len;
                char *packJson = yyjson_mut_write_opts(doc, 0, &alc, &len, nullptr);
                std::shared_ptr<std::string> packMessage;
                if (packJson) {
                    packMessage = std::make_shared<std::string>(packJson, len);
                    alc.free(alc.ctx, packJson);
                }
                yyjson_mut_doc_free(doc);
                return packMessage;
            }
        };

        class UnPackProtocolParser {
                public:
                   UnPackProtocolParser()
                   : pool(4096)
                   {

                   }
                   UnPackProtocolParser(const UnPackProtocolParser&) = delete;
                   UnPackProtocolParser& operator=(const UnPackProtocolParser&) = delete;

                public:
                    std::shared_ptr<std::string> parseWsgIdFromMsg(const std::shared_ptr<std::string>& packMsg) {
                        return parseWsgIdFromMsg(std::string_view(packMsg->data(), packMsg->size()));
                    }

                    std::shared_ptr<std::string> parseWsgIdFromMsg(const std::string_view& packMsg) {
                        if (packMsg.empty()) {
                            std::shared_ptr<std::string> toWsgId;
                            return toWsgId;
                        }
                        if (packMsg[0] == '{') {
                            return parseWsgIdFromJson(packMsg);
                        } else {
                            return parseWsgIdFromBinaryKV(packMsg);
                        }
                    }
               private:
                   std::shared_ptr<std::string> parseWsgIdFromBinaryKV(const std::string_view& packMessage) {
                       const char* buffer = packMessage.data();
                       if (buffer[0] != 'b') {
                           std::shared_ptr<std::string> toWsgId;
                           return toWsgId;
                       }
                       uint8_t version = buffer[1];
                       Input  input(buffer, 2, packMessage.length());
                       while (input.hasNext()) {
                           char k = input.readByte();
                           if (k == 'w') { //wsgId
                               std::string_view wsgId = input.readBinary();
                               return pool.fromStringView(wsgId);
                           } else {
                               input.skipBinary();
                           }
                       }
                       std::shared_ptr<std::string> toWsgId;
                       return toWsgId;
                   }
                   std::shared_ptr<std::string> parseWsgIdFromJson(const std::string_view& message) {
                            //fast improve parse seed by order json to avoid json parser
                            if (message.starts_with(wsgId_json_prefix)) {
                                auto pos = message.find('"', wsgId_json_prefix.size() + 1);
                                if (pos > 0) {
                                    char* from = (char*)message.data() + wsgId_json_prefix.size();
                                    size_t length = pos - wsgId_json_prefix.size();
                                    if (length < 64) {
                                        return pool.getString(from, length);
                                    } else {
                                        return std::make_shared<std::string>(from, length);
                                    }
                                }
                            }

                            simdjson::ondemand::document  doc;
                            simdjson::padded_string paddedJson = simdjson::padded_string(message);
                            auto error = parser.iterate(paddedJson).get(doc);
                            std::shared_ptr<std::string> toWsgId;
                            if (error) {
                                if (wsgDebug) {
                                    std::cout << "parseWsgIdFromJson wrong json format message" << std::endl;
                                }
                                return toWsgId;
                            }
                            auto wsgId = doc["wsgId"].get_string();
                            if (wsgId.error()) {
                                if (wsgDebug) {
                                    std::cout << "parseWsgIdFromJson json missing wsgId" << std::endl;
                                }
                                return toWsgId;
                            }
                            return std::make_shared<std::string>(wsgId.value().data(), wsgId.value().size());

                }

                private:
                   ShortStringPool pool;
                   simdjson::ondemand::parser parser;
                private:
                   static constexpr std::string wsgId_json_prefix = R"({"wsgId":")";
            };
    }
}

#endif //UNPACK_PACK_PROTOCOL_PARSER_H
