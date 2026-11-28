#include <jni.h>
#include <cstdint>
#include <string>
#include <utility>
#include "mindmesh/knowledge_graph.hpp"
#include "mindmesh/reasoning_engine.hpp"

namespace {
struct Session { mindmesh::KnowledgeGraph graph; mindmesh::ReasoningEngine reasoning; };
Session* session(jlong handle) { return reinterpret_cast<Session*>(static_cast<std::uintptr_t>(handle)); }
std::string from_java(JNIEnv* env, jstring value) {
    if (!value) return {};
    const char* chars = env->GetStringUTFChars(value, nullptr);
    if (!chars) return {};
    std::string result(chars);
    env->ReleaseStringUTFChars(value, chars);
    return result;
}
jstring to_java(JNIEnv* env, const std::string& value) { return env->NewStringUTF(value.c_str()); }
std::string json_escape(const std::string& value) {
    std::string out; out.reserve(value.size() + 8);
    for (unsigned char c : value) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    constexpr char hex[] = "0123456789abcdef";
                    out += "\\u00";
                    out += hex[(c >> 4) & 0x0f];
                    out += hex[c & 0x0f];
                } else out += static_cast<char>(c);
        }
    }
    return out;
}
}
extern "C" JNIEXPORT jlong JNICALL Java_com_mindmesh_app_NativeMindMesh_nativeCreate(JNIEnv*, jobject) {
    return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(new Session()));
}
extern "C" JNIEXPORT void JNICALL Java_com_mindmesh_app_NativeMindMesh_nativeDestroy(JNIEnv*, jobject, jlong h) { delete session(h); }
extern "C" JNIEXPORT jboolean JNICALL Java_com_mindmesh_app_NativeMindMesh_nativeAddEntity(JNIEnv* e,jobject,jlong h,jstring id,jstring name,jstring type) {
    auto* s=session(h); if(!s) return JNI_FALSE;
    return s->graph.add_entity({from_java(e,id),from_java(e,name),from_java(e,type)})?JNI_TRUE:JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_mindmesh_app_NativeMindMesh_nativeAddFact(JNIEnv* e,jobject,jlong h,jstring id,jstring sub,jstring pred,jstring obj,jstring source,jdouble confidence,jboolean inferred) {
    auto* s=session(h); if(!s) return JNI_FALSE;
    return s->graph.add_fact({from_java(e,id),from_java(e,sub),from_java(e,pred),from_java(e,obj),from_java(e,source),static_cast<double>(confidence),inferred == JNI_TRUE})?JNI_TRUE:JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_mindmesh_app_NativeMindMesh_nativeUpdateEntity(JNIEnv* e,jobject,jlong h,jstring id,jstring name,jstring type) {
    auto* s=session(h); if(!s) return JNI_FALSE;
    return s->graph.update_entity({from_java(e,id),from_java(e,name),from_java(e,type)})?JNI_TRUE:JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_mindmesh_app_NativeMindMesh_nativeRemoveFact(JNIEnv* e,jobject,jlong h,jstring id) {
    auto* s=session(h); if(!s) return JNI_FALSE; return s->graph.remove_fact(from_java(e,id))?JNI_TRUE:JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_mindmesh_app_NativeMindMesh_nativeRemoveEntity(JNIEnv* e,jobject,jlong h,jstring id) {
    auto* s=session(h); if(!s) return JNI_FALSE; return s->graph.remove_entity(from_java(e,id))?JNI_TRUE:JNI_FALSE;
}
extern "C" JNIEXPORT jint JNICALL Java_com_mindmesh_app_NativeMindMesh_nativeRunInference(JNIEnv*,jobject,jlong h) {
    auto* s=session(h); if(!s) return -1; return static_cast<jint>(s->reasoning.run_rules(s->graph).new_facts.size());
}
extern "C" JNIEXPORT jstring JNICALL Java_com_mindmesh_app_NativeMindMesh_nativeSummary(JNIEnv* e,jobject,jlong h) {
    auto* s=session(h); if(!s) return to_java(e,"0|0");
    return to_java(e,std::to_string(s->graph.entities().size())+"|"+std::to_string(s->graph.facts().size()));
}
extern "C" JNIEXPORT jstring JNICALL Java_com_mindmesh_app_NativeMindMesh_nativeSnapshot(JNIEnv* e,jobject,jlong h) {
    auto* s=session(h); if(!s) return to_java(e,"{\"entities\":[],\"facts\":[]}");
    std::string out="{\"version\":1,\"entities\":["; bool first=true;
    for(const auto& x:s->graph.entities()) { if(!first) out+=','; first=false; out+="{\"id\":\""+json_escape(x.id)+"\",\"name\":\""+json_escape(x.name)+"\",\"type\":\""+json_escape(x.type)+"\"}"; }
    out+="],\"facts\":["; first=true;
    for(const auto& x:s->graph.facts()) { if(!first) out+=','; first=false; out+="{\"id\":\""+json_escape(x.id)+"\",\"subject\":\""+json_escape(x.subject_id)+"\",\"predicate\":\""+json_escape(x.predicate)+"\",\"object\":\""+json_escape(x.object_id)+"\",\"source\":\""+json_escape(x.source)+"\",\"confidence\":"+std::to_string(x.confidence)+",\"inferred\":"+(x.inferred?"true":"false")+"}"; }
    out+="]}"; return to_java(e,out);
}
extern "C" JNIEXPORT void JNICALL Java_com_mindmesh_app_NativeMindMesh_nativeClear(JNIEnv*,jobject,jlong h) { if(auto* s=session(h)) s->graph.clear(); }
