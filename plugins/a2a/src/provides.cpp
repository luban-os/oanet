// The plugin: one image for every system that speaks A2A for whoever opens it.
import std;
import luban.oanet.a2a;
import openkal.plugin;

constinit openkal::plugin::provides<openanet::Conversion, luban::oanet::A2a> a2a;
